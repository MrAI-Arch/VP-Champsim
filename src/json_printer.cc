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

#include <algorithm>
#include <cmath>
#include <numeric>
#include <ratio>
#include <utility>
#include <nlohmann/json.hpp>

#include "stats_printer.h"

namespace
{
template <typename N, typename D>
auto json_ratio(N num, D denom)
{
  if (denom > 0) {
    return nlohmann::json{std::ceil(num) / std::ceil(denom)};
  }
  return nlohmann::json{};
}
} // namespace

void to_json(nlohmann::json& j, const O3_CPU::stats_type& stats)
{
  constexpr std::array types{branch_type::BRANCH_DIRECT_JUMP, branch_type::BRANCH_INDIRECT,      branch_type::BRANCH_CONDITIONAL,
                             branch_type::BRANCH_DIRECT_CALL, branch_type::BRANCH_INDIRECT_CALL, branch_type::BRANCH_RETURN};

  auto total_mispredictions = std::ceil(
      std::accumulate(std::begin(types), std::end(types), 0LL, [btm = stats.branch_type_misses](auto acc, auto next) { return acc + btm.value_or(next, 0); }));

  std::map<std::string, std::size_t> mpki{};
  for (auto type : types) {
    mpki.emplace(branch_type_names.at(champsim::to_underlying(type)), stats.branch_type_misses.value_or(type, 0));
  }

  j = nlohmann::json{{"instructions", stats.instrs()},
                     {"cycles", stats.cycles()},
                     {"Avg ROB occupancy at mispredict", json_ratio(stats.total_rob_occupancy_at_branch_mispredict, total_mispredictions)},
                     {"mispredict", mpki},
                     {"value prediction",
                      {{"load instructions", stats.total_load_instructions},
                       {"eligible load instructions", stats.total_value_prediction_candidates},
                       {"predictions", stats.total_value_predictions},
                       {"correct predictions", stats.total_value_predictions - stats.value_mispredictions},
                       {"mispredictions", stats.value_mispredictions},
                       {"accuracy", json_ratio(100 * (stats.total_value_predictions - stats.value_mispredictions), stats.total_value_predictions)},
                       {"load coverage", json_ratio(100 * stats.total_value_predictions, stats.total_load_instructions)},
                       {"correct load coverage",
                        json_ratio(100 * (stats.total_value_predictions - stats.value_mispredictions), stats.total_load_instructions)},
                       {"eligible load coverage", json_ratio(100 * stats.total_value_predictions, stats.total_value_prediction_candidates)},
                       {"eligible correct load coverage",
                        json_ratio(100 * (stats.total_value_predictions - stats.value_mispredictions), stats.total_value_prediction_candidates)},
                       {"MPKI", json_ratio(std::kilo::num * stats.value_mispredictions, stats.instrs())},
                       {"Avg ROB occupancy at value mispredict", json_ratio(stats.total_rob_occupancy_at_value_mispredict, stats.value_mispredictions)}}}};
}

void to_json(nlohmann::json& j, const CACHE::stats_type& stats)
{
  using hits_value_type = typename decltype(stats.hits)::value_type;
  using misses_value_type = typename decltype(stats.misses)::value_type;
  using mshr_merge_value_type = typename decltype(stats.mshr_merge)::value_type;
  using mshr_return_value_type = typename decltype(stats.mshr_return)::value_type;

  const auto dynamic_expansion_denominator = stats.vp_total_cache_lines * stats.vp_dynamic_cycles;
  std::map<std::string, nlohmann::json> statsmap;
  statsmap.emplace("prefetch requested", stats.pf_requested);
  statsmap.emplace("prefetch issued", stats.pf_issued);
  statsmap.emplace("useful prefetch", stats.pf_useful);
  statsmap.emplace("useless prefetch", stats.pf_useless);
  statsmap.emplace("value prediction capacity",
                   nlohmann::json{{"cache lines", stats.vp_total_cache_lines},
                                  {"correct load accesses", stats.vp_correct_load_accesses},
                                  {"unique cachelines", stats.vp_unique_lines},
                                  {"max expansion ratio", json_ratio(stats.vp_unique_lines + stats.vp_total_cache_lines, stats.vp_total_cache_lines)},
                                  {"final marked resident cachelines", stats.vp_resident_marked_lines_final},
                                  {"final evictable resident cachelines", stats.vp_resident_evictable_lines_final},
                                  {"final partial conflict resident cachelines", stats.vp_resident_partial_conflict_lines_final},
                                  {"final marked expansion ratio",
                                   json_ratio(stats.vp_resident_marked_lines_final + stats.vp_total_cache_lines, stats.vp_total_cache_lines)},
                                  {"final evictable expansion ratio",
                                   json_ratio(stats.vp_resident_evictable_lines_final + stats.vp_total_cache_lines, stats.vp_total_cache_lines)},
                                  {"dynamic cycles", stats.vp_dynamic_cycles},
                                  {"dynamic average marked resident cachelines",
                                   json_ratio(stats.vp_dynamic_marked_line_cycles, stats.vp_dynamic_cycles)},
                                  {"dynamic average evictable resident cachelines",
                                   json_ratio(stats.vp_dynamic_evictable_line_cycles, stats.vp_dynamic_cycles)},
                                  {"dynamic average partial conflict resident cachelines",
                                   json_ratio(stats.vp_dynamic_partial_conflict_line_cycles, stats.vp_dynamic_cycles)},
                                  {"dynamic marked expansion ratio",
                                   json_ratio(dynamic_expansion_denominator + stats.vp_dynamic_marked_line_cycles, dynamic_expansion_denominator)},
                                  {"dynamic evictable expansion ratio",
                                   json_ratio(dynamic_expansion_denominator + stats.vp_dynamic_evictable_line_cycles, dynamic_expansion_denominator)},
                                  {"evictable episodes", stats.vp_evictable_episodes},
                                  {"evictable to conflict episodes", stats.vp_evictable_to_conflict_episodes},
                                  {"average evictable lifetime",
                                   json_ratio(stats.vp_dynamic_evictable_line_cycles, stats.vp_evictable_episodes)}});

  uint64_t total_downstream_demands = stats.mshr_return.total();
  for (std::size_t cpu = 0; cpu < NUM_CPUS; ++cpu)
    total_downstream_demands -= stats.mshr_return.value_or(std::pair{access_type::PREFETCH, cpu}, mshr_return_value_type{});

  statsmap.emplace("miss latency", std::ceil(stats.total_miss_latency_cycles) / std::ceil(total_downstream_demands));
  for (const auto type : {access_type::LOAD, access_type::RFO, access_type::PREFETCH, access_type::WRITE, access_type::TRANSLATION}) {
    std::vector<hits_value_type> hits;
    std::vector<misses_value_type> misses;
    std::vector<mshr_merge_value_type> mshr_merges;

    for (std::size_t cpu = 0; cpu < NUM_CPUS; ++cpu) {
      hits.push_back(stats.hits.value_or(std::pair{type, cpu}, hits_value_type{}));
      misses.push_back(stats.misses.value_or(std::pair{type, cpu}, misses_value_type{}));
      mshr_merges.push_back(stats.mshr_merge.value_or(std::pair{type, cpu}, mshr_merge_value_type{}));
    }

    statsmap.emplace(access_type_names.at(champsim::to_underlying(type)), nlohmann::json{{"hit", hits}, {"miss", misses}, {"mshr_merge", mshr_merges}});
  }

  j = statsmap;
}

void to_json(nlohmann::json& j, const DRAM_CHANNEL::stats_type stats)
{
  j = nlohmann::json{{"RQ ROW_BUFFER_HIT", stats.RQ_ROW_BUFFER_HIT},
                     {"RQ ROW_BUFFER_MISS", stats.RQ_ROW_BUFFER_MISS},
                     {"WQ ROW_BUFFER_HIT", stats.WQ_ROW_BUFFER_HIT},
                     {"WQ ROW_BUFFER_MISS", stats.WQ_ROW_BUFFER_MISS},
                     {"AVG DBUS CONGESTED CYCLE", (std::ceil(stats.dbus_cycle_congested) / std::ceil(stats.dbus_count_congested))},
                     {"REFRESHES ISSUED", stats.refresh_cycles}};
}

namespace champsim
{
void to_json(nlohmann::json& j, const champsim::phase_stats stats)
{
  std::map<std::string, nlohmann::json> roi_stats;
  roi_stats.emplace("cores", stats.roi_cpu_stats);
  roi_stats.emplace("DRAM", stats.roi_dram_stats);
  for (auto x : stats.roi_cache_stats) {
    roi_stats.emplace(x.name, x);
  }

  std::map<std::string, nlohmann::json> sim_stats;
  sim_stats.emplace("cores", stats.sim_cpu_stats);
  sim_stats.emplace("DRAM", stats.sim_dram_stats);
  for (auto x : stats.sim_cache_stats) {
    sim_stats.emplace(x.name, x);
  }

  std::map<std::string, nlohmann::json> statsmap{{"name", stats.name}, {"traces", stats.trace_names}};
  statsmap.emplace("roi", roi_stats);
  statsmap.emplace("sim", sim_stats);
  j = statsmap;
}
} // namespace champsim

void champsim::json_printer::print(std::vector<phase_stats>& stats) { stream << nlohmann::json::array_t{std::begin(stats), std::end(stats)}; }
