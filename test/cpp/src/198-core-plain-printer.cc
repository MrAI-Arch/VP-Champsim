#include <catch.hpp>

#include "core_stats.h"
#include "stats_printer.h"

TEST_CASE("An empty core stats prints zero")
{
  cpu_stats given{};
  given.name = "test_cpu";

  std::vector<std::string> expected{"test_cpu cumulative IPC: - instructions: 0 cycles: 0",
                                    "test_cpu Branch Prediction Accuracy: -% MPKI: - Average ROB Occupancy at Mispredict: -",
                                    "test_cpu Value Prediction Load Instructions: 0 // dynamic load instructions seen by the VP frontend path",
                                    "test_cpu Value Prediction Eligible Load Instructions: 0 // loads with a copied value in the VP trace",
                                    "test_cpu Value Prediction Predictions: 0 // loads for which the predictor returned a value",
                                    "test_cpu Value Prediction Correct Predictions: 0 // predictions - mispredictions",
                                    "test_cpu Value Prediction Mispredictions: 0 // predicted value did not match the traced load value",
                                    "test_cpu Value Prediction Accuracy: -% // 100 * correct_predictions / predictions",
                                    "test_cpu Value Prediction Load Coverage: -% // 100 * predictions / dynamic_load_instructions",
                                    "test_cpu Value Prediction Eligible Load Coverage: -% // 100 * predictions / eligible_load_instructions",
                                    "test_cpu Value Prediction MPKI: - // 1000 * value_mispredictions / retired_instructions",
                                    "test_cpu Value Prediction Average ROB Occupancy at Mispredict: - // sum_ROB_occupancy_at_value_mispredict / value_mispredictions",
                                    "Branch type MPKI",
                                    "BRANCH_DIRECT_JUMP: -",
                                    "BRANCH_INDIRECT: -",
                                    "BRANCH_CONDITIONAL: -",
                                    "BRANCH_DIRECT_CALL: -",
                                    "BRANCH_INDIRECT_CALL: -",
                                    "BRANCH_RETURN: -"};

  REQUIRE_THAT(champsim::plain_printer::format(given), Catch::Matchers::RangeEquals(expected));
}

TEST_CASE("The number of instructions and cycles modifies the IPC")
{
  cpu_stats given{};
  given.name = "test_cpu";
  given.begin_instrs = 0;
  given.begin_cycles = 0;
  given.end_instrs = 100;
  given.end_cycles = 50;

  std::vector<std::string> expected{"test_cpu cumulative IPC: 2 instructions: 100 cycles: 50",
                                    "test_cpu Branch Prediction Accuracy: -% MPKI: 0 Average ROB Occupancy at Mispredict: -",
                                    "test_cpu Value Prediction Load Instructions: 0 // dynamic load instructions seen by the VP frontend path",
                                    "test_cpu Value Prediction Eligible Load Instructions: 0 // loads with a copied value in the VP trace",
                                    "test_cpu Value Prediction Predictions: 0 // loads for which the predictor returned a value",
                                    "test_cpu Value Prediction Correct Predictions: 0 // predictions - mispredictions",
                                    "test_cpu Value Prediction Mispredictions: 0 // predicted value did not match the traced load value",
                                    "test_cpu Value Prediction Accuracy: -% // 100 * correct_predictions / predictions",
                                    "test_cpu Value Prediction Load Coverage: -% // 100 * predictions / dynamic_load_instructions",
                                    "test_cpu Value Prediction Eligible Load Coverage: -% // 100 * predictions / eligible_load_instructions",
                                    "test_cpu Value Prediction MPKI: 0 // 1000 * value_mispredictions / retired_instructions",
                                    "test_cpu Value Prediction Average ROB Occupancy at Mispredict: - // sum_ROB_occupancy_at_value_mispredict / value_mispredictions",
                                    "Branch type MPKI",
                                    "BRANCH_DIRECT_JUMP: 0",
                                    "BRANCH_INDIRECT: 0",
                                    "BRANCH_CONDITIONAL: 0",
                                    "BRANCH_DIRECT_CALL: 0",
                                    "BRANCH_INDIRECT_CALL: 0",
                                    "BRANCH_RETURN: 0"};

  REQUIRE_THAT(champsim::plain_printer::format(given), Catch::Matchers::RangeEquals(expected));
}

TEST_CASE("The number of mispredictions modifies the MPKI")
{
  auto num_misses = 255;
  auto [line_index, miss_type, expected_line] =
      GENERATE(as<std::tuple<std::size_t, branch_type, std::string>>{}, std::tuple{13, branch_type::BRANCH_DIRECT_JUMP, "BRANCH_DIRECT_JUMP: 255"},
               std::tuple{14, branch_type::BRANCH_INDIRECT, "BRANCH_INDIRECT: 255"},
               std::tuple{15, branch_type::BRANCH_CONDITIONAL, "BRANCH_CONDITIONAL: 255"},
               std::tuple{16, branch_type::BRANCH_DIRECT_CALL, "BRANCH_DIRECT_CALL: 255"},
               std::tuple{17, branch_type::BRANCH_INDIRECT_CALL, "BRANCH_INDIRECT_CALL: 255"}, std::tuple{18, branch_type::BRANCH_RETURN, "BRANCH_RETURN: 255"});

  cpu_stats given{};
  given.name = "test_cpu";
  given.begin_instrs = 0;
  given.begin_cycles = 0;
  given.end_instrs = 1000;
  given.end_cycles = 500;
  given.total_branch_types.set(miss_type, 2 * num_misses);
  given.branch_type_misses.set(miss_type, num_misses);

  std::vector<std::string> expected{"test_cpu cumulative IPC: 2 instructions: 1000 cycles: 500",
                                    "test_cpu Branch Prediction Accuracy: 50% MPKI: 255 Average ROB Occupancy at Mispredict: 0",
                                    "test_cpu Value Prediction Load Instructions: 0 // dynamic load instructions seen by the VP frontend path",
                                    "test_cpu Value Prediction Eligible Load Instructions: 0 // loads with a copied value in the VP trace",
                                    "test_cpu Value Prediction Predictions: 0 // loads for which the predictor returned a value",
                                    "test_cpu Value Prediction Correct Predictions: 0 // predictions - mispredictions",
                                    "test_cpu Value Prediction Mispredictions: 0 // predicted value did not match the traced load value",
                                    "test_cpu Value Prediction Accuracy: -% // 100 * correct_predictions / predictions",
                                    "test_cpu Value Prediction Load Coverage: -% // 100 * predictions / dynamic_load_instructions",
                                    "test_cpu Value Prediction Eligible Load Coverage: -% // 100 * predictions / eligible_load_instructions",
                                    "test_cpu Value Prediction MPKI: 0 // 1000 * value_mispredictions / retired_instructions",
                                    "test_cpu Value Prediction Average ROB Occupancy at Mispredict: - // sum_ROB_occupancy_at_value_mispredict / value_mispredictions",
                                    "Branch type MPKI",
                                    "BRANCH_DIRECT_JUMP: 0",
                                    "BRANCH_INDIRECT: 0",
                                    "BRANCH_CONDITIONAL: 0",
                                    "BRANCH_DIRECT_CALL: 0",
                                    "BRANCH_INDIRECT_CALL: 0",
                                    "BRANCH_RETURN: 0"};
  expected.at(line_index) = expected_line;

  REQUIRE_THAT(champsim::plain_printer::format(given), Catch::Matchers::RangeEquals(expected));
}

TEST_CASE("The ROB occupancy modifies the flush penalty")
{
  auto num_misses = 100;

  cpu_stats given{};
  given.name = "test_cpu";
  given.begin_instrs = 0;
  given.begin_cycles = 0;
  given.end_instrs = 1000;
  given.end_cycles = 500;
  given.total_branch_types.set(branch_type::BRANCH_DIRECT_JUMP, 2 * num_misses);
  given.branch_type_misses.set(branch_type::BRANCH_DIRECT_JUMP, num_misses);
  given.total_rob_occupancy_at_branch_mispredict = (uint64_t)(10 * num_misses);

  std::vector<std::string> expected{"test_cpu cumulative IPC: 2 instructions: 1000 cycles: 500",
                                    "test_cpu Branch Prediction Accuracy: 50% MPKI: 100 Average ROB Occupancy at Mispredict: 10",
                                    "test_cpu Value Prediction Load Instructions: 0 // dynamic load instructions seen by the VP frontend path",
                                    "test_cpu Value Prediction Eligible Load Instructions: 0 // loads with a copied value in the VP trace",
                                    "test_cpu Value Prediction Predictions: 0 // loads for which the predictor returned a value",
                                    "test_cpu Value Prediction Correct Predictions: 0 // predictions - mispredictions",
                                    "test_cpu Value Prediction Mispredictions: 0 // predicted value did not match the traced load value",
                                    "test_cpu Value Prediction Accuracy: -% // 100 * correct_predictions / predictions",
                                    "test_cpu Value Prediction Load Coverage: -% // 100 * predictions / dynamic_load_instructions",
                                    "test_cpu Value Prediction Eligible Load Coverage: -% // 100 * predictions / eligible_load_instructions",
                                    "test_cpu Value Prediction MPKI: 0 // 1000 * value_mispredictions / retired_instructions",
                                    "test_cpu Value Prediction Average ROB Occupancy at Mispredict: - // sum_ROB_occupancy_at_value_mispredict / value_mispredictions",
                                    "Branch type MPKI",
                                    "BRANCH_DIRECT_JUMP: 100",
                                    "BRANCH_INDIRECT: 0",
                                    "BRANCH_CONDITIONAL: 0",
                                    "BRANCH_DIRECT_CALL: 0",
                                    "BRANCH_INDIRECT_CALL: 0",
                                    "BRANCH_RETURN: 0"};

  REQUIRE_THAT(champsim::plain_printer::format(given), Catch::Matchers::RangeEquals(expected));
}

TEST_CASE("Value predictor statistics report prediction accuracy and load coverage")
{
  cpu_stats given{};
  given.name = "test_cpu";
  given.end_instrs = 1000;
  given.end_cycles = 500;
  given.total_load_instructions = 200;
  given.total_value_prediction_candidates = 160;
  given.total_value_predictions = 80;
  given.value_mispredictions = 20;
  given.total_rob_occupancy_at_value_mispredict = 200;

  const auto result = champsim::plain_printer::format(given);
  REQUIRE(result.at(4) == "test_cpu Value Prediction Predictions: 80 // loads for which the predictor returned a value");
  REQUIRE(result.at(5) == "test_cpu Value Prediction Correct Predictions: 60 // predictions - mispredictions");
  REQUIRE(result.at(7) == "test_cpu Value Prediction Accuracy: 75% // 100 * correct_predictions / predictions");
  REQUIRE(result.at(8) == "test_cpu Value Prediction Load Coverage: 40% // 100 * predictions / dynamic_load_instructions");
  REQUIRE(result.at(9) == "test_cpu Value Prediction Eligible Load Coverage: 50% // 100 * predictions / eligible_load_instructions");
  REQUIRE(result.at(10) == "test_cpu Value Prediction MPKI: 20 // 1000 * value_mispredictions / retired_instructions");
  REQUIRE(result.at(11)
          == "test_cpu Value Prediction Average ROB Occupancy at Mispredict: 10 // sum_ROB_occupancy_at_value_mispredict / value_mispredictions");
}
