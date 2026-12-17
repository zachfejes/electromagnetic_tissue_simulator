#pragma once

/// @file
/// @brief How a property table interpolates along its frequency axis.

#include <cstdint>

namespace ets {

/// @brief How a property table interpolates between its frequency points (D-124).
enum class FrequencyScale : std::uint8_t {
  /// Linearly in @f$ f @f$. Points may include 0 Hz.
  Linear,
  /// Linearly in @f$ \log_{10} f @f$, suited to data spanning decades. Every point must be
  /// greater than 0 Hz.
  Logarithmic,
};

} // namespace ets
