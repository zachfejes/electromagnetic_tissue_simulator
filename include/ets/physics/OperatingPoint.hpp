#pragma once

/// @file
/// @brief The frequency and temperatures at which materials are evaluated.

#include <map>
#include <string>

namespace ets {

/// @brief The frequency and temperatures at which a simulation's materials are evaluated (D-125).
///
/// `MaterialAssignment::evaluate` checks every value (D-134).
struct OperatingPoint {
  double frequency;   ///< Frequency, in Hz: finite and at least 0 (0 for statics, D-131).
  double temperature; ///< Temperature, in K, of every region not in `regionTemperatures`: finite
                      ///< and greater than 0.
  // The initializer lets callers omit this field from a designated initializer without a
  // -Wmissing-field-initializers warning.
  // NOLINTBEGIN(readability-redundant-member-init)
  std::map<std::string, double>
      regionTemperatures{}; ///< Temperature, in K, of individual volume regions, by region name:
                            ///< each finite and greater than 0.
  // NOLINTEND(readability-redundant-member-init)
};

} // namespace ets
