#ifndef VP_LVP_H
#define VP_LVP_H

#include <array>
#include <cstdint>
#include <optional>

#include "address.h"
#include "modules.h"
#include "msl/fwcounter.h"

class lvp : champsim::modules::value_predictor
{
  static constexpr std::size_t TABLE_SIZE = 16384;
  static constexpr std::size_t PRIME = 16381;
  static constexpr std::size_t CONFIDENCE_BITS = 2;

  struct entry {
    champsim::address tag{};
    uint64_t value = 0;
    bool valid = false;
    champsim::msl::fwcounter<CONFIDENCE_BITS> confidence{};
  };

  std::array<entry, TABLE_SIZE> table{};

  [[nodiscard]] static constexpr auto hash(champsim::address ip) { return ip.to<unsigned long>() % PRIME; }

public:
  using value_predictor::value_predictor;

  void initialize_value_predictor();
  std::optional<uint64_t> predict_value(champsim::address ip);
  void last_value_result(champsim::address ip, uint64_t value);
};

#endif
