#include "cache_stats.h"

cache_stats operator-(cache_stats lhs, cache_stats rhs)
{
  cache_stats result;
  result.pf_requested = lhs.pf_requested - rhs.pf_requested;
  result.pf_issued = lhs.pf_issued - rhs.pf_issued;
  result.pf_useful = lhs.pf_useful - rhs.pf_useful;
  result.pf_useless = lhs.pf_useless - rhs.pf_useless;
  result.pf_fill = lhs.pf_fill - rhs.pf_fill;

  result.vp_total_cache_lines = lhs.vp_total_cache_lines;
  result.vp_correct_load_accesses = lhs.vp_correct_load_accesses - rhs.vp_correct_load_accesses;
  result.vp_unique_lines = lhs.vp_unique_lines;
  result.vp_resident_marked_lines_final = lhs.vp_resident_marked_lines_final;
  result.vp_resident_evictable_lines_final = lhs.vp_resident_evictable_lines_final;
  result.vp_resident_partial_conflict_lines_final = lhs.vp_resident_partial_conflict_lines_final;
  result.vp_dynamic_cycles = lhs.vp_dynamic_cycles - rhs.vp_dynamic_cycles;
  result.vp_dynamic_marked_line_cycles = lhs.vp_dynamic_marked_line_cycles - rhs.vp_dynamic_marked_line_cycles;
  result.vp_dynamic_evictable_line_cycles = lhs.vp_dynamic_evictable_line_cycles - rhs.vp_dynamic_evictable_line_cycles;
  result.vp_dynamic_partial_conflict_line_cycles = lhs.vp_dynamic_partial_conflict_line_cycles - rhs.vp_dynamic_partial_conflict_line_cycles;
  result.vp_evictable_episodes = lhs.vp_evictable_episodes - rhs.vp_evictable_episodes;
  result.vp_evictable_to_conflict_episodes = lhs.vp_evictable_to_conflict_episodes - rhs.vp_evictable_to_conflict_episodes;

  result.hits = lhs.hits - rhs.hits;
  result.misses = lhs.misses - rhs.misses;
  result.mshr_merge = lhs.mshr_merge - rhs.mshr_merge;
  result.mshr_return = lhs.mshr_return - rhs.mshr_return;

  result.total_miss_latency_cycles = lhs.total_miss_latency_cycles - rhs.total_miss_latency_cycles;
  return result;
}
