#pragma once

/// @file
/// @brief The error thrown when a mesh and a scenario don't match.

#include "ets/core/Error.hpp"

#include <string>
#include <vector>

namespace ets {

/// @brief Thrown when the names a scenario uses don't match a mesh's regions (D-92).
///
/// Every mismatch is reported at once, in structured lists and in the message.
class ScenarioMismatchError : public Error {
public:
  /// @brief The mismatches found by `checkMeshAgainstScenario`.
  struct Mismatches {
    std::vector<std::string> missingMaterials;  ///< Material names no region has.
    std::vector<std::string> missingBoundaries; ///< Boundary names no region has.
    std::vector<std::string> wrongKind;         ///< Names that match a region of the other kind.
    std::vector<std::string> unusedRegions;     ///< Regions the scenario doesn't name.
  };

  /// @brief Creates the error.
  /// @param mismatches Every mismatch found.
  /// @param message A description listing them all.
  ScenarioMismatchError(Mismatches mismatches, const std::string &message);

  /// @return Material names no region has, in scenario order.
  [[nodiscard]] const std::vector<std::string> &missingMaterials() const noexcept;
  /// @return Boundary names no region has, in scenario order.
  [[nodiscard]] const std::vector<std::string> &missingBoundaries() const noexcept;
  /// @return Names that match a region of the other kind, in scenario order (D-93).
  [[nodiscard]] const std::vector<std::string> &wrongKind() const noexcept;
  /// @return Regions the scenario doesn't name, in mesh region order (D-95).
  [[nodiscard]] const std::vector<std::string> &unusedRegions() const noexcept;

private:
  Mismatches mismatches_;
};

} // namespace ets
