#include "lvp.h"

#include <algorithm>

void lvp::initialize_value_predictor()
{
  std::fill(std::begin(table), std::end(table), entry{});
}

std::optional<uint64_t> lvp::predict_value(champsim::address ip)
{
  const auto& table_entry = table[hash(ip)];
  if (table_entry.valid && table_entry.tag == ip && table_entry.confidence.value() >= (table_entry.confidence.maximum / 2)) {
    return table_entry.value;
  }

  return {};
}

void lvp::last_value_result(champsim::address ip, uint64_t value)
{
  auto& table_entry = table[hash(ip)];
  if (!table_entry.valid || table_entry.tag != ip) {
    table_entry = {ip, value, true, {}};
    return;
  }

  if (table_entry.value == value) {
    table_entry.confidence += 1;
  } else {
    table_entry.value = value;
    table_entry.confidence -= 1;
  }
}
