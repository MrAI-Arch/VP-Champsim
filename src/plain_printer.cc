/*
 *    Copyright 2023 The ChampSim Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <cmath>
#include <numeric>
#include <ratio>
#include <string_view> // for string_view
#include <utility>
#include <vector>
#include <fmt/chrono.h>
#include <fmt/core.h>
#include <fmt/ostream.h>

#include "stats_printer.h"

namespace
{
template <typename N, typename D>
auto print_ratio(N num, D denom)
{
  if (denom > 0) {
    return fmt::format("{:.4g}", std::ceil(num) / std::ceil(denom));
  }
  return std::string{"-"};
}

template <typename N, typename D>
auto print_ratio_precise(N num, D denom)
{
  if (denom > 0) {
    return fmt::format("{:.6g}", std::ceil(num) / std::ceil(denom));
  }
  return std::string{"-"};
}
} // namespace

std::vector<std::string> champsim::plain_printer::format(O3_CPU::stats_type stats)
{
  constexpr std::array types{branch_type::BRANCH_DIRECT_JUMP, branch_type::BRANCH_INDIRECT,      branch_type::BRANCH_CONDITIONAL,
                             branch_type::BRANCH_DIRECT_CALL, branch_type::BRANCH_INDIRECT_CALL, branch_type::BRANCH_RETURN};
  auto total_branch = std::ceil(
      std::accumulate(std::begin(types), std::end(types), 0LL, [tbt = stats.total_branch_types](auto acc, auto next) { return acc + tbt.value_or(next, 0); }));
  auto total_mispredictions = std::ceil(
      std::accumulate(std::begin(types), std::end(types), 0LL, [btm = stats.branch_type_misses](auto acc, auto next) { return acc + btm.value_or(next, 0); }));

  std::vector<std::string> lines{};
  lines.push_back(fmt::format("{} cumulative IPC: {} instructions: {} cycles: {}", stats.name, ::print_ratio(stats.instrs(), stats.cycles()), stats.instrs(),
                              stats.cycles()));

  lines.push_back(fmt::format("{} Branch Prediction Accuracy: {}% MPKI: {} Average ROB Occupancy at Mispredict: {}", stats.name,
                              ::print_ratio(100 * (total_branch - total_mispredictions), total_branch),
                              ::print_ratio(std::kilo::num * total_mispredictions, stats.instrs()),
                              ::print_ratio(stats.total_rob_occupancy_at_branch_mispredict, total_mispredictions)));

  lines.push_back(fmt::format("{} Value Prediction Load Instructions: {} // dynamic load instructions seen by the VP frontend path",
                              stats.name, stats.total_load_instructions));
  lines.push_back(fmt::format("{} Value Prediction Eligible Load Instructions: {} // loads with a copied value in the VP trace",
                              stats.name, stats.total_value_prediction_candidates));
  lines.push_back(fmt::format("{} Value Prediction Predictions: {} // loads for which the predictor returned a value",
                              stats.name, stats.total_value_predictions));
  lines.push_back(fmt::format("{} Value Prediction Correct Predictions: {} // predictions - mispredictions",
                              stats.name, stats.total_value_predictions - stats.value_mispredictions));
  lines.push_back(fmt::format("{} Value Prediction Mispredictions: {} // predicted value did not match the traced load value",
                              stats.name, stats.value_mispredictions));
  lines.push_back(fmt::format("{} Value Prediction Accuracy: {}% // 100 * correct_predictions / predictions",
                              stats.name, ::print_ratio(100 * (stats.total_value_predictions - stats.value_mispredictions), stats.total_value_predictions)));
  lines.push_back(fmt::format("{} Value Prediction Load Coverage: {}% // 100 * predictions / dynamic_load_instructions; dynamic_load_instructions counts instructions with at least one source_memory entry",
                              stats.name, ::print_ratio(100 * stats.total_value_predictions, stats.total_load_instructions)));
  lines.push_back(fmt::format("{} Value Prediction Correct Load Coverage: {}% // 100 * correct_predictions / dynamic_load_instructions; this is the fraction of all dynamic load instructions that VP actually hit",
                              stats.name,
                              ::print_ratio(100 * (stats.total_value_predictions - stats.value_mispredictions), stats.total_load_instructions)));
  lines.push_back(fmt::format("{} Value Prediction Eligible Load Coverage: {}% // 100 * predictions / eligible_load_instructions; eligible_load_instructions are loads whose trace contains a copied load value",
                              stats.name, ::print_ratio(100 * stats.total_value_predictions, stats.total_value_prediction_candidates)));
  lines.push_back(fmt::format("{} Value Prediction Eligible Correct Load Coverage: {}% // 100 * correct_predictions / eligible_load_instructions",
                              stats.name,
                              ::print_ratio(100 * (stats.total_value_predictions - stats.value_mispredictions),
                                            stats.total_value_prediction_candidates)));
  lines.push_back(fmt::format("{} Value Prediction MPKI: {} // 1000 * value_mispredictions / retired_instructions",
                              stats.name, ::print_ratio(std::kilo::num * stats.value_mispredictions, stats.instrs())));
  lines.push_back(fmt::format("{} Value Prediction Average ROB Occupancy at Mispredict: {} // sum_ROB_occupancy_at_value_mispredict / value_mispredictions",
                              stats.name, ::print_ratio(stats.total_rob_occupancy_at_value_mispredict, stats.value_mispredictions)));

  lines.emplace_back("Branch type MPKI");
  for (auto idx : types) {
    lines.push_back(fmt::format("{}: {}", branch_type_names.at(champsim::to_underlying(idx)),
                                ::print_ratio(std::kilo::num * stats.branch_type_misses.value_or(idx, 0), stats.instrs())));
  }

  return lines;
}

std::vector<std::string> champsim::plain_printer::format(CACHE::stats_type stats)
{
  using hits_value_type = typename decltype(stats.hits)::value_type;
  using misses_value_type = typename decltype(stats.misses)::value_type;
  using mshr_merge_value_type = typename decltype(stats.mshr_merge)::value_type;
  using mshr_return_value_type = typename decltype(stats.mshr_return)::value_type;

  std::vector<std::size_t> cpus;

  // build a vector of all existing cpus
  auto stat_keys = {stats.hits.get_keys(), stats.misses.get_keys(), stats.mshr_merge.get_keys(), stats.mshr_return.get_keys()};
  for (auto keys : stat_keys) {
    std::transform(std::begin(keys), std::end(keys), std::back_inserter(cpus), [](auto val) { return val.second; });
  }
  std::sort(std::begin(cpus), std::end(cpus));
  auto uniq_end = std::unique(std::begin(cpus), std::end(cpus));
  cpus.erase(uniq_end, std::end(cpus));

  if (cpus.empty() && stats.vp_total_cache_lines > 0) {
    for (std::size_t cpu = 0; cpu < NUM_CPUS; ++cpu) {
      cpus.push_back(cpu);
    }
  }

  for (const auto type : {access_type::LOAD, access_type::RFO, access_type::PREFETCH, access_type::WRITE, access_type::TRANSLATION}) {
    for (auto cpu : cpus) {
      stats.hits.allocate(std::pair{type, cpu});
      stats.misses.allocate(std::pair{type, cpu});
      stats.mshr_merge.allocate(std::pair{type, cpu});
      stats.mshr_return.allocate(std::pair{type, cpu});
    }
  }

  std::vector<std::string> lines{};
  for (auto cpu : cpus) {
    hits_value_type total_hits = 0;
    misses_value_type total_misses = 0;
    mshr_merge_value_type total_mshr_merge = 0;
    mshr_return_value_type total_mshr_return = 0;
    for (const auto type : {access_type::LOAD, access_type::RFO, access_type::PREFETCH, access_type::WRITE, access_type::TRANSLATION}) {
      total_hits += stats.hits.value_or(std::pair{type, cpu}, hits_value_type{});
      total_misses += stats.misses.value_or(std::pair{type, cpu}, misses_value_type{});
      total_mshr_merge += stats.mshr_merge.value_or(std::pair{type, cpu}, mshr_merge_value_type{});
      total_mshr_return += stats.mshr_return.value_or(std::pair{type, cpu}, mshr_merge_value_type{});
    }

    fmt::format_string<std::string_view, std::string_view, int, int, int> hitmiss_fmtstr{
        "cpu{}->{} {:<12s} ACCESS: {:10d} HIT: {:10d} MISS: {:10d} MSHR_MERGE: {:10d}"};
    lines.push_back(fmt::format(hitmiss_fmtstr, cpu, stats.name, "TOTAL", total_hits + total_misses, total_hits, total_misses, total_mshr_merge));
    for (const auto type : {access_type::LOAD, access_type::RFO, access_type::PREFETCH, access_type::WRITE, access_type::TRANSLATION}) {
      lines.push_back(
          fmt::format(hitmiss_fmtstr, cpu, stats.name, access_type_names.at(champsim::to_underlying(type)),
                      stats.hits.value_or(std::pair{type, cpu}, hits_value_type{}) + stats.misses.value_or(std::pair{type, cpu}, misses_value_type{}),
                      stats.hits.value_or(std::pair{type, cpu}, hits_value_type{}), stats.misses.value_or(std::pair{type, cpu}, misses_value_type{}),
                      stats.mshr_merge.value_or(std::pair{type, cpu}, mshr_merge_value_type{})));
    }

    lines.push_back(fmt::format("cpu{}->{} PREFETCH REQUESTED: {:10} ISSUED: {:10} USEFUL: {:10} USELESS: {:10}", cpu, stats.name, stats.pf_requested,
                                stats.pf_issued, stats.pf_useful, stats.pf_useless));

    uint64_t total_downstream_demands = total_mshr_return - stats.mshr_return.value_or(std::pair{access_type::PREFETCH, cpu}, mshr_return_value_type{});
    lines.push_back(
        fmt::format("cpu{}->{} AVERAGE MISS LATENCY: {} cycles", cpu, stats.name, ::print_ratio(stats.total_miss_latency_cycles, total_downstream_demands)));

    if (stats.vp_total_cache_lines > 0) {
      const bool has_vp_activity = stats.vp_correct_load_accesses > 0 || stats.vp_unique_lines > 0 || stats.vp_resident_marked_lines_final > 0
                                   || stats.vp_dynamic_marked_line_cycles > 0 || stats.vp_dynamic_evictable_line_cycles > 0
                                   || stats.vp_dynamic_partial_conflict_line_cycles > 0 || stats.vp_evictable_episodes > 0;
      const auto vp_count = [has_vp_activity](uint64_t value) { return has_vp_activity ? value : 0; };
      const auto vp_ratio = [has_vp_activity](auto numerator, auto denominator) {
        if (!has_vp_activity) {
          return std::string{"0"};
        }
        return ::print_ratio(numerator, denominator);
      };
      const auto vp_ratio_precise = [has_vp_activity](auto numerator, auto denominator) {
        if (!has_vp_activity) {
          return std::string{"0"};
        }
        return ::print_ratio_precise(numerator, denominator);
      };
      const auto dynamic_expansion_denominator = stats.vp_total_cache_lines * stats.vp_dynamic_cycles;
      lines.push_back(fmt::format("cpu{}->{} VP Correct Load Accesses: {} // VP-correct demand loads that reached this cache", cpu, stats.name,
                                  vp_count(stats.vp_correct_load_accesses)));
      lines.push_back(fmt::format("cpu{}->{} VP Total Cachelines: {} // NUM_SET * NUM_WAY; denominator used by VP expansion ratios", cpu, stats.name,
                                  stats.vp_total_cache_lines));
      lines.push_back(fmt::format("cpu{}->{} VP Unique Cachelines: {} // unique cacheline tags touched by VP-correct loads in this cache", cpu, stats.name,
                                  vp_count(stats.vp_unique_lines)));
      lines.push_back(fmt::format("cpu{}->{} VP Max Expansion Ratio: {} // (unique_vp_cachelines + cache_lines) / cache_lines", cpu, stats.name,
                                  vp_ratio_precise(stats.vp_unique_lines + stats.vp_total_cache_lines, stats.vp_total_cache_lines)));
      lines.push_back(fmt::format("cpu{}->{} VP Final Marked Resident Cachelines: {} // resident lines with any byte marked by a correct VP load at phase end",
                                  cpu, stats.name, vp_count(stats.vp_resident_marked_lines_final)));
      lines.push_back(fmt::format("cpu{}->{} VP Final Evictable Resident Cachelines: {} // final marked lines with no observed non-VP load bytes",
                                  cpu, stats.name, vp_count(stats.vp_resident_evictable_lines_final)));
      lines.push_back(
          fmt::format("cpu{}->{} VP Final Partial/Conflict Resident Cachelines: {} // final marked lines that also have normal non-VP load byte marks", cpu,
                      stats.name, vp_count(stats.vp_resident_partial_conflict_lines_final)));
      lines.push_back(fmt::format("cpu{}->{} VP Final Marked Expansion Ratio: {} // (final_marked_resident_lines + cache_lines) / cache_lines; optimistic final capacity if every marked line could be kicked",
                                  cpu, stats.name,
                                  vp_ratio_precise(stats.vp_resident_marked_lines_final + stats.vp_total_cache_lines, stats.vp_total_cache_lines)));
      lines.push_back(fmt::format("cpu{}->{} VP Final Evictable Expansion Ratio: {} // (final_evictable_resident_lines + cache_lines) / cache_lines; conservative final capacity after excluding lines with any non-VP load byte marks",
                                  cpu, stats.name,
                                  vp_ratio_precise(stats.vp_resident_evictable_lines_final + stats.vp_total_cache_lines, stats.vp_total_cache_lines)));
      lines.push_back(fmt::format("cpu{}->{} VP Dynamic Cycles: {} // T in line-cycle statistics; cycles integrated from phase begin to phase end",
                                  cpu, stats.name, vp_count(stats.vp_dynamic_cycles)));
      lines.push_back(fmt::format("cpu{}->{} VP Dynamic Avg Marked Resident Cachelines: {} // marked_line_cycles / T; time-weighted average resident lines with any VP-covered byte",
                                  cpu, stats.name, vp_ratio(stats.vp_dynamic_marked_line_cycles, stats.vp_dynamic_cycles)));
      lines.push_back(fmt::format("cpu{}->{} VP Dynamic Avg Evictable Resident Cachelines: {} // evictable_line_cycles / T; time-weighted average lines with VP bytes and no non-VP byte marks",
                                  cpu, stats.name, vp_ratio(stats.vp_dynamic_evictable_line_cycles, stats.vp_dynamic_cycles)));
      lines.push_back(fmt::format("cpu{}->{} VP Dynamic Avg Partial/Conflict Resident Cachelines: {} // partial_conflict_line_cycles / T; time-weighted average marked lines that also have normal-load byte marks",
                                  cpu, stats.name, vp_ratio(stats.vp_dynamic_partial_conflict_line_cycles, stats.vp_dynamic_cycles)));
      lines.push_back(fmt::format("cpu{}->{} VP Dynamic Avg Marked Expansion Ratio: {} // 1 + marked_line_cycles / (cache_lines * T); optimistic capacity if every marked line could be kicked",
                                  cpu, stats.name,
                                  vp_ratio_precise(dynamic_expansion_denominator + stats.vp_dynamic_marked_line_cycles, dynamic_expansion_denominator)));
      lines.push_back(fmt::format("cpu{}->{} VP Dynamic Evictable Expansion Ratio: {} // 1 + evictable_line_cycles / (cache_lines * T); conservative dynamic capacity from truly evictable resident lines",
                                  cpu, stats.name,
                                  vp_ratio_precise(dynamic_expansion_denominator + stats.vp_dynamic_evictable_line_cycles, dynamic_expansion_denominator)));
      lines.push_back(fmt::format("cpu{}->{} VP Evictable Episodes: {} // count of resident-line intervals that became evictable; measures how many eviction opportunities VP created",
                                  cpu, stats.name, vp_count(stats.vp_evictable_episodes)));
      lines.push_back(fmt::format("cpu{}->{} VP Evictable-to-Conflict Episodes: {} // evictable line later got a non-VP byte mark before leaving cache; estimates extra-miss risk if it had been kicked",
                                  cpu, stats.name, vp_count(stats.vp_evictable_to_conflict_episodes)));
      lines.push_back(fmt::format("cpu{}->{} VP Avg Evictable Lifetime: {} cycles // evictable_line_cycles / evictable_episodes; average time window where one VP-created eviction opportunity stayed valid",
                                  cpu, stats.name, vp_ratio(stats.vp_dynamic_evictable_line_cycles, stats.vp_evictable_episodes)));
    }
  }

  return lines;
}

std::vector<std::string> champsim::plain_printer::format(DRAM_CHANNEL::stats_type stats)
{
  std::vector<std::string> lines{};
  lines.push_back(fmt::format("{} RQ ROW_BUFFER_HIT: {:10}", stats.name, stats.RQ_ROW_BUFFER_HIT));
  lines.push_back(fmt::format("  ROW_BUFFER_MISS: {:10}", stats.RQ_ROW_BUFFER_MISS));
  lines.push_back(fmt::format("  AVG DBUS CONGESTED CYCLE: {}", ::print_ratio(stats.dbus_cycle_congested, stats.dbus_count_congested)));
  lines.push_back(fmt::format("{} WQ ROW_BUFFER_HIT: {:10}", stats.name, stats.WQ_ROW_BUFFER_HIT));
  lines.push_back(fmt::format("  ROW_BUFFER_MISS: {:10}", stats.WQ_ROW_BUFFER_MISS));
  lines.push_back(fmt::format("  FULL: {:10}", stats.WQ_FULL));

  if (stats.refresh_cycles > 0)
    lines.push_back(fmt::format("{} REFRESHES ISSUED: {:10}", stats.name, stats.refresh_cycles));
  else
    lines.push_back(fmt::format("{} REFRESHES ISSUED: -", stats.name));

  return lines;
}

void champsim::plain_printer::print(champsim::phase_stats& stats)
{
  auto lines = format(stats);
  std::copy(std::begin(lines), std::end(lines), std::ostream_iterator<std::string>(stream, "\n"));
}

std::vector<std::string> champsim::plain_printer::format(champsim::phase_stats& stats)
{
  std::vector<std::string> lines{};
  lines.push_back(fmt::format("=== {} ===", stats.name));

  int i = 0;
  for (auto tn : stats.trace_names) {
    lines.push_back(fmt::format("CPU {} runs {}", i++, tn));
  }

  if (NUM_CPUS > 1) {
    lines.emplace_back("");
    lines.emplace_back("Total Simulation Statistics (not including warmup)");

    for (const auto& stat : stats.sim_cpu_stats) {
      auto sublines = format(stat);
      lines.emplace_back("");
      std::move(std::begin(sublines), std::end(sublines), std::back_inserter(lines));
      lines.emplace_back("");
    }

    for (const auto& stat : stats.sim_cache_stats) {
      auto sublines = format(stat);
      std::move(std::begin(sublines), std::end(sublines), std::back_inserter(lines));
    }
  }

  lines.emplace_back("");
  lines.emplace_back("Region of Interest Statistics");

  for (const auto& stat : stats.roi_cpu_stats) {
    auto sublines = format(stat);
    lines.emplace_back("");
    std::move(std::begin(sublines), std::end(sublines), std::back_inserter(lines));
    lines.emplace_back("");
  }

  for (const auto& stat : stats.roi_cache_stats) {
    auto sublines = format(stat);
    std::move(std::begin(sublines), std::end(sublines), std::back_inserter(lines));
  }

  lines.emplace_back("");
  lines.emplace_back("DRAM Statistics");
  for (const auto& stat : stats.roi_dram_stats) {
    auto sublines = format(stat);
    lines.emplace_back("");
    std::move(std::begin(sublines), std::end(sublines), std::back_inserter(lines));
  }

  lines.emplace_back("");
  lines.emplace_back("VP Dynamic Capacity Formula");
  lines.emplace_back("E(t) = current evictable resident cachelines");
  lines.emplace_back("M(t) = current marked resident cachelines");
  lines.emplace_back("P(t) = current partial/conflict resident cachelines");
  lines.emplace_back("C = total cachelines = NUM_SET * NUM_WAY");
  lines.emplace_back("T = ROI cycles");
  lines.emplace_back("VP Dynamic Avg Evictable Resident Cachelines = integral E(t) dt / T");
  lines.emplace_back("VP Dynamic Evictable Expansion Ratio = 1 + integral E(t) dt / (C * T)");
  lines.emplace_back("VP Dynamic Avg Marked Resident Cachelines = integral M(t) dt / T");
  lines.emplace_back("VP Dynamic Avg Marked Expansion Ratio = 1 + integral M(t) dt / (C * T)");
  lines.emplace_back("VP Dynamic Avg Partial/Conflict Resident Cachelines = integral P(t) dt / T");
  lines.emplace_back("Discrete implementation updates before every cache-block VP state transition:");
  lines.emplace_back("  evictable_line_cycles += current_evictable_lines * (now - last_update_cycle)");
  lines.emplace_back("  marked_line_cycles += current_marked_lines * (now - last_update_cycle)");
  lines.emplace_back("  partial_line_cycles += current_partial_lines * (now - last_update_cycle)");

  return lines;
}

void champsim::plain_printer::print(std::vector<phase_stats>& stats)
{
  for (auto p : stats) {
    print(p);
  }
}
