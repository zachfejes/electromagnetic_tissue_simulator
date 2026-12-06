#include "ets/core/ScenarioMismatchError.hpp"

#include "ets/core/Error.hpp"

#include <string>
#include <utility>
#include <vector>

namespace ets {

ScenarioMismatchError::ScenarioMismatchError(Mismatches mismatches, const std::string &message)
    : Error(message), mismatches_(std::move(mismatches)) {}

const std::vector<std::string> &ScenarioMismatchError::missingMaterials() const noexcept {
  return mismatches_.missingMaterials;
}

const std::vector<std::string> &ScenarioMismatchError::missingBoundaries() const noexcept {
  return mismatches_.missingBoundaries;
}

const std::vector<std::string> &ScenarioMismatchError::wrongKind() const noexcept {
  return mismatches_.wrongKind;
}

const std::vector<std::string> &ScenarioMismatchError::unusedRegions() const noexcept {
  return mismatches_.unusedRegions;
}

} // namespace ets
