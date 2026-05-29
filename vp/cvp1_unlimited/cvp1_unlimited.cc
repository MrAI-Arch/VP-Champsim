#include "cvp1_unlimited.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "cvp.h"
#include "instruction.h"
#include "trace_instruction.h"

bool getPrediction(uint64_t seq_no, uint64_t pc, uint8_t piece, uint64_t& predicted_value);
void updatePredictor(uint64_t seq_no, uint64_t actual_addr, uint64_t actual_value, uint64_t actual_latency);
void speculativeUpdate(uint64_t seq_no, bool eligible, uint8_t prediction_result, uint64_t pc, uint64_t next_pc, InstClass insn, uint8_t piece,
                       uint64_t src1, uint64_t src2, uint64_t src3, uint64_t dst);
void beginPredictor(int argc_other, char** argv_other);

namespace
{
struct cvp1_runtime_debug {
  bool enabled = false;
  uint64_t limit = 0;
  uint64_t period = 0;
  uint64_t predictions = 0;
  uint64_t predicted = 0;
  uint64_t speculative_updates = 0;
  uint64_t result_updates = 0;
  uint64_t last_reported_update = 0;
};

cvp1_runtime_debug& runtime_debug()
{
  static cvp1_runtime_debug state;
  return state;
}

uint64_t getenv_u64(const char* name, uint64_t fallback)
{
  const char* value = std::getenv(name);
  if (value == nullptr || *value == '\0') {
    return fallback;
  }
  char* end = nullptr;
  auto parsed = std::strtoull(value, &end, 0);
  return (end != value) ? parsed : fallback;
}

bool getenv_bool(const char* name)
{
  const char* value = std::getenv(name);
  return value != nullptr && *value != '\0' && std::strtoull(value, nullptr, 0) != 0;
}

InstClass to_inst_class(const cvp1_unlimited::prediction_context& ctx)
{
  if ((ctx.instr_type & VP_INSTR_BRANCH) != 0) {
    if (ctx.branch_type == BRANCH_CONDITIONAL || ctx.branch_type == BRANCH_OTHER) {
      return condBranchInstClass;
    }
    if (ctx.branch_type == BRANCH_INDIRECT || ctx.branch_type == BRANCH_INDIRECT_CALL || ctx.branch_type == BRANCH_RETURN) {
      return uncondIndirectBranchInstClass;
    }
    return uncondDirectBranchInstClass;
  }

  if ((ctx.instr_type & VP_INSTR_LOAD) != 0) {
    return loadInstClass;
  }
  if ((ctx.instr_type & VP_INSTR_STORE) != 0) {
    return storeInstClass;
  }
  if ((ctx.instr_type & VP_INSTR_ALU) != 0) {
    return aluInstClass;
  }
  return undefInstClass;
}

uint64_t logical_reg_or_invalid(uint8_t index, uint8_t count)
{
  return index < count ? index : 0xdeadbeef;
}

bool should_print_event(uint64_t count)
{
  const auto& dbg = runtime_debug();
  return dbg.enabled && ((dbg.limit > 0 && count <= dbg.limit) || (dbg.period > 0 && (count % dbg.period) == 0));
}

void print_memory_status(const char* stage)
{
  if (!runtime_debug().enabled) {
    return;
  }

  std::ifstream status{"/proc/self/status"};
  std::string line;
  std::string vm_size = "unknown";
  std::string vm_rss = "unknown";
  std::string vm_hwm = "unknown";
  while (std::getline(status, line)) {
    if (line.rfind("VmSize:", 0) == 0) {
      vm_size = line.substr(7);
    } else if (line.rfind("VmRSS:", 0) == 0) {
      vm_rss = line.substr(6);
    } else if (line.rfind("VmHWM:", 0) == 0) {
      vm_hwm = line.substr(6);
    }
  }

  std::fprintf(stderr, "[CVP1_DEBUG] stage=%s memory VmSize=%s VmRSS=%s VmHWM=%s\n", stage, vm_size.c_str(), vm_rss.c_str(), vm_hwm.c_str());
}

void print_debug_state(const char* stage, uint64_t seq_no, const Cvp1DebugState& state)
{
  std::fprintf(stderr,
               "[CVP1_DEBUG] stage=%s seq=%lu winner=%s predicted=%d stride=%d hcvp=%d vsep=%d vtage=%d value=0x%lx pc=0x%lx "
               "SafeStride=%d LastMispHCVP=%d LastMispVSEP=%d LastMispVT=%d counters{stride=%d/%d,hcvp=%d/%d,vsep=%d/%d,vtage=%d/%d}\n",
               stage, seq_no, cvp1_debug_source_name(state.winner), state.predicted, state.predstride, state.predhcvp, state.predvsep,
               state.predvtage, state.predicted_value, state.pc, state.safe_stride, state.last_misp_hcvp, state.last_misp_vsep,
               state.last_misp_vt, state.stride_predictions, state.stride_mispredictions, state.hcvp_predictions, state.hcvp_mispredictions,
               state.vsep_predictions, state.vsep_mispredictions, state.vtage_predictions, state.vtage_mispredictions);
}
} // namespace

void cvp1_unlimited::initialize_value_predictor()
{
  beginPredictor(0, nullptr);

  auto& dbg = runtime_debug();
  dbg.enabled = getenv_bool("CVP1_DEBUG");
  dbg.limit = getenv_u64("CVP1_DEBUG_LIMIT", 32);
  dbg.period = getenv_u64("CVP1_DEBUG_PERIOD", 10000000);
  dbg.predictions = 0;
  dbg.predicted = 0;
  dbg.speculative_updates = 0;
  dbg.result_updates = 0;
  dbg.last_reported_update = 0;

  if (dbg.enabled) {
    cvp1_debug_reset();
    const auto& storage = cvp1_debug_storage_sizes();
    std::fprintf(stderr,
                 "[CVP1_DEBUG] initialized limit=%lu period=%lu static_predictor_arrays={STR=%zu,Vtage=%zu,VSEP=%zu,LCVT=%zu,Update=%zu}\n",
                 dbg.limit, dbg.period, storage.str, storage.vtage, storage.vsep, storage.lcvt, storage.update);
    print_memory_status("initialize");
  }
}

std::optional<uint64_t> cvp1_unlimited::predict_value(const prediction_context& ctx)
{
  auto& dbg = runtime_debug();
  if (dbg.enabled) {
    ++dbg.predictions;
  }

  uint64_t predicted_value = 0;
  if (ctx.eligible && getPrediction(ctx.instr_id, ctx.ip.to<uint64_t>(), ctx.piece, predicted_value)) {
    if (dbg.enabled) {
      ++dbg.predicted;
      if (should_print_event(dbg.predictions)) {
        print_debug_state("predict", ctx.instr_id, cvp1_debug_state(ctx.instr_id));
      }
    }
    return predicted_value;
  }

  if (dbg.enabled && should_print_event(dbg.predictions)) {
    std::fprintf(stderr,
                 "[CVP1_DEBUG] stage=predict seq=%lu no_prediction eligible=%d pc=0x%lx total_predict_calls=%lu total_predictions=%lu\n",
                 ctx.instr_id, ctx.eligible, ctx.ip.to<uint64_t>(), dbg.predictions, dbg.predicted);
  }
  return {};
}

void cvp1_unlimited::speculative_update(const prediction_context& ctx)
{
  auto& dbg = runtime_debug();
  if (dbg.enabled) {
    ++dbg.speculative_updates;
  }

  speculativeUpdate(ctx.instr_id, ctx.eligible, ctx.prediction_result, ctx.ip.to<uint64_t>(), ctx.next_ip.to<uint64_t>(), to_inst_class(ctx), ctx.piece,
                    logical_reg_or_invalid(0, ctx.num_sources), logical_reg_or_invalid(1, ctx.num_sources), logical_reg_or_invalid(2, ctx.num_sources),
                    logical_reg_or_invalid(0, ctx.num_destinations));

  if (dbg.enabled && should_print_event(dbg.speculative_updates)) {
    std::fprintf(stderr,
                 "[CVP1_DEBUG] stage=spec_update seq=%lu eligible=%d predicted=%d correct=%d result=%u type=%u srcs=%u dsts=%u next_pc=0x%lx\n",
                 ctx.instr_id, ctx.eligible, ctx.predicted, ctx.prediction_correct, ctx.prediction_result, ctx.instr_type, ctx.num_sources,
                 ctx.num_destinations, ctx.next_ip.to<uint64_t>());
    print_debug_state("spec_update_state", ctx.instr_id, cvp1_debug_state(ctx.instr_id));
  }
}

void cvp1_unlimited::last_value_result(const result_context& ctx)
{
  auto& dbg = runtime_debug();
  if (dbg.enabled) {
    ++dbg.result_updates;
  }

  if (ctx.eligible) {
    updatePredictor(ctx.instr_id, 0, ctx.value, ctx.latency);
  }

  if (dbg.enabled && (should_print_event(dbg.result_updates) || (dbg.period > 0 && dbg.result_updates - dbg.last_reported_update >= dbg.period))) {
    dbg.last_reported_update = dbg.result_updates;
    print_memory_status("result_memory");
    std::fprintf(stderr,
                 "[CVP1_DEBUG] stage=result seq=%lu eligible=%d predicted=%d correct=%d value=0x%lx latency=%lu total_predict_calls=%lu "
                 "total_predictions=%lu total_spec_updates=%lu total_results=%lu\n",
                 ctx.instr_id, ctx.eligible, ctx.predicted, ctx.prediction_correct, ctx.value, ctx.latency, dbg.predictions, dbg.predicted,
                 dbg.speculative_updates, dbg.result_updates);
    print_debug_state("result_state", ctx.instr_id, cvp1_debug_state(ctx.instr_id));
  }
}
