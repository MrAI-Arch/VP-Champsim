#ifndef VP_CVP1_UNLIMITED_H
#define VP_CVP1_UNLIMITED_H

#include <cstdint>
#include <optional>

#include "modules.h"

class cvp1_unlimited : champsim::modules::value_predictor
{
public:
  using value_predictor::value_predictor;
  using prediction_context = champsim::modules::value_predictor::prediction_context;
  using result_context = champsim::modules::value_predictor::result_context;

  void initialize_value_predictor();
  std::optional<uint64_t> predict_value(const prediction_context& ctx);
  void speculative_update(const prediction_context& ctx);
  void last_value_result(const result_context& ctx);
};

#endif
