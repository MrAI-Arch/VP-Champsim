#ifndef CACHE_STATS_H
#define CACHE_STATS_H

#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

#include "channel.h"
#include "event_counter.h"

struct cache_stats {
  std::string name;
  // prefetch stats
  uint64_t pf_requested = 0;
  uint64_t pf_issued = 0;
  uint64_t pf_useful = 0;
  uint64_t pf_useless = 0;
  uint64_t pf_fill = 0;

  uint64_t vp_total_cache_lines = 0;
  uint64_t vp_correct_load_accesses = 0;
  uint64_t vp_unique_lines = 0;
  uint64_t vp_resident_marked_lines_final = 0;
  uint64_t vp_resident_evictable_lines_final = 0;
  uint64_t vp_resident_partial_conflict_lines_final = 0;
  uint64_t vp_dynamic_cycles = 0;
  uint64_t vp_dynamic_marked_line_cycles = 0;
  uint64_t vp_dynamic_evictable_line_cycles = 0;
  uint64_t vp_dynamic_partial_conflict_line_cycles = 0;
  uint64_t vp_evictable_episodes = 0;
  uint64_t vp_evictable_to_conflict_episodes = 0;

  champsim::stats::event_counter<std::pair<access_type, std::remove_cv_t<decltype(NUM_CPUS)>>> hits = {};
  champsim::stats::event_counter<std::pair<access_type, std::remove_cv_t<decltype(NUM_CPUS)>>> misses = {};
  champsim::stats::event_counter<std::pair<access_type, std::remove_cv_t<decltype(NUM_CPUS)>>> mshr_merge = {};
  champsim::stats::event_counter<std::pair<access_type, std::remove_cv_t<decltype(NUM_CPUS)>>> mshr_return = {};

  long total_miss_latency_cycles{};
};

cache_stats operator-(cache_stats lhs, cache_stats rhs);

#endif
