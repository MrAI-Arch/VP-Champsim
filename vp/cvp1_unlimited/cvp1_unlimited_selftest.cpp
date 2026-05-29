#include "cvp.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

bool getPrediction(uint64_t seq_no, uint64_t pc, uint8_t piece, uint64_t& predicted_value);
void updatePredictor(uint64_t seq_no, uint64_t actual_addr, uint64_t actual_value, uint64_t actual_latency);
void speculativeUpdate(uint64_t seq_no, bool eligible, uint8_t prediction_result, uint64_t pc, uint64_t next_pc, InstClass insn, uint8_t piece,
                       uint64_t src1, uint64_t src2, uint64_t src3, uint64_t dst);

namespace
{
constexpr uint64_t invalid_reg = 0xdeadbeef;

struct StepResult {
  bool predicted = false;
  uint64_t predicted_value = 0;
  Cvp1DebugState prediction_state{};
  Cvp1DebugState speculative_state{};
};

StepResult load_step(uint64_t seq_no, uint64_t pc, uint64_t actual_value, uint64_t latency = 1, uint8_t piece = 0)
{
  StepResult result;
  result.predicted = getPrediction(seq_no, pc, piece, result.predicted_value);
  result.prediction_state = cvp1_debug_state(seq_no);

  const auto prediction_result = result.predicted ? static_cast<uint8_t>(result.predicted_value == actual_value ? 1 : 0) : static_cast<uint8_t>(2);
  speculativeUpdate(seq_no, true, prediction_result, pc, pc + 4, loadInstClass, piece, 1, 2, 3, 4);
  result.speculative_state = cvp1_debug_state(seq_no);
  updatePredictor(seq_no, 0, actual_value, latency);
  return result;
}

void branch_step(uint64_t seq_no, uint64_t pc, uint64_t next_pc, InstClass klass = condBranchInstClass)
{
  speculativeUpdate(seq_no, false, 2, pc, next_pc, klass, 0, invalid_reg, invalid_reg, invalid_reg, invalid_reg);
}

void require(bool condition, const std::string& message)
{
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

void pass(const std::string& name)
{
  std::cout << "PASS: " << name << '\n';
}

void test_branch_path_history()
{
  cvp1_debug_reset();
  const auto before = cvp1_debug_state(0);
  branch_step(1, 0x4000, 0x5000);
  const auto taken = cvp1_debug_state(1);
  require(taken.gpath0 != before.gpath0, "taken branch should update global path history");
  require(taken.gtargeth != before.gtargeth, "taken branch should update target history");

  branch_step(2, 0x6000, 0x6004);
  const auto fallthrough = cvp1_debug_state(2);
  require(fallthrough.gpath0 == taken.gpath0, "fallthrough branch should not change path history");
  require(fallthrough.gtargeth == taken.gtargeth, "fallthrough branch should not change target history");
  pass("branch/path history update gate");
}

void test_stride_predictor()
{
  cvp1_debug_reset();
  constexpr uint64_t pc = 0x1000;
  bool observed = false;
  uint64_t seq = 1;

  for (uint64_t i = 0; i < 1200; ++i, ++seq) {
    const auto actual = 1000 + (i * 8);
    const auto step = load_step(seq, pc, actual);
    observed = observed || (step.prediction_state.predstride && step.predicted && step.predicted_value == actual);
  }

  require(observed, "E-stride should learn a stable +8 value stream");
  pass("E-stride prediction trigger");
}

void test_hcvp_predictor()
{
  cvp1_debug_reset();
  constexpr uint64_t pc = 0x2000;
  bool observed = false;
  uint64_t seq = 1;
  uint64_t value = 5000;

  for (uint64_t i = 0; i < 2600; ++i, ++seq) {
    value += (i & 1) ? 24 : 8;
    const auto step = load_step(seq, pc, value);
    observed = observed || (step.prediction_state.predhcvp && step.predicted && step.predicted_value == value);
  }

  require(observed, "HCVP should learn a repeated delta-history pattern");
  pass("HCVP prediction trigger");
}

void test_vsep_predictor()
{
  cvp1_debug_reset();
  constexpr uint64_t pc = 0x3000;
  bool observed = false;
  uint64_t seq = 1;

  for (uint64_t i = 0; i < 1800; ++i, ++seq) {
    const auto step = load_step(seq, pc, 0xabcddcba);
    observed = observed || (step.prediction_state.predvsep && step.predicted && step.predicted_value == 0xabcddcba);
  }

  require(observed, "VSEP should learn a stable same-PC last-value stream");
  pass("VSEP prediction trigger");
}

void test_vtage_predictor()
{
  cvp1_debug_reset();
  constexpr uint64_t pc = 0x4000;
  bool observed = false;
  uint64_t seq = 1;

  for (uint64_t i = 0; i < 1800; ++i, ++seq) {
    const auto step = load_step(seq, pc, 0x12345678);
    observed = observed || (step.prediction_state.predvtage && step.predicted && step.predicted_value == 0x12345678);
  }

  require(observed, "VTAGE should learn a stable same-PC value stream");
  pass("VTAGE prediction trigger");
}

void test_priority_when_multiple_predictors_hit()
{
  cvp1_debug_reset();
  constexpr uint64_t pc = 0x5000;
  bool observed_multiple = false;
  uint64_t seq = 1;

  for (uint64_t i = 0; i < 2200; ++i, ++seq) {
    const auto step = load_step(seq, pc, 0x7777);
    const auto& state = step.prediction_state;
    const auto active_count = static_cast<int>(state.predstride) + static_cast<int>(state.predhcvp) + static_cast<int>(state.predvsep)
                              + static_cast<int>(state.predvtage);
    if (active_count >= 2) {
      observed_multiple = true;
      if (state.predvtage) {
        require(state.winner == cvp1_debug_vtage, "VTAGE should win over lower-priority predictions");
      } else if (state.predvsep) {
        require(state.winner == cvp1_debug_vsep, "VSEP should win over HCVP/E-stride predictions");
      } else if (state.predhcvp) {
        require(state.winner == cvp1_debug_hcvp, "HCVP should win over E-stride predictions");
      }
    }
  }

  require(observed_multiple, "training stream should create overlapping predictor hits");
  pass("prediction priority");
}

void test_recent_mispredict_suppression()
{
  cvp1_debug_reset();
  constexpr uint64_t pc = 0x6000;
  uint64_t seq = 1;
  bool has_vtage = false;
  bool has_vsep = false;
  bool has_hcvp = false;

  for (uint64_t i = 0; i < 2600; ++i, ++seq) {
    const auto step = load_step(seq, pc, 0xaaaa);
    has_vtage = has_vtage || step.prediction_state.predvtage;
    has_vsep = has_vsep || step.prediction_state.predvsep;
    has_hcvp = has_hcvp || step.prediction_state.predhcvp;
  }
  require(has_vtage || has_vsep || has_hcvp, "at least one gated predictor should be trained before the forced miss");

  const auto miss = load_step(seq++, pc, 0xbbbb);
  require(miss.predicted && miss.predicted_value != 0xbbbb, "forced value change should create a value misprediction");

  if (miss.prediction_state.predvtage) {
    require(miss.speculative_state.last_misp_vt == 0, "VTAGE miss should reset LastMispVT");
  }
  if (miss.prediction_state.predvsep) {
    require(miss.speculative_state.last_misp_vsep == 0, "VSEP miss should reset LastMispVSEP");
  }
  if (miss.prediction_state.predhcvp) {
    require(miss.speculative_state.last_misp_hcvp == 0, "HCVP miss should reset LastMispHCVP");
  }

  const auto suppressed = load_step(seq++, pc, 0xbbbb);
  if (miss.prediction_state.predvtage) {
    require(!suppressed.prediction_state.predvtage, "VTAGE should be suppressed immediately after a VTAGE miss");
  }
  if (miss.prediction_state.predvsep) {
    require(!suppressed.prediction_state.predvsep, "VSEP should be suppressed immediately after a VSEP miss");
  }
  if (miss.prediction_state.predhcvp) {
    require(!suppressed.prediction_state.predhcvp, "HCVP should be suppressed immediately after an HCVP miss");
  }
  pass("recent-mispredict suppression");
}
} // namespace

int main()
{
  test_branch_path_history();
  test_stride_predictor();
  test_hcvp_predictor();
  test_vsep_predictor();
  test_vtage_predictor();
  test_priority_when_multiple_predictors_hit();
  test_recent_mispredict_suppression();
  std::cout << "PASS: cvp1_unlimited selftest complete\n";
  return 0;
}
