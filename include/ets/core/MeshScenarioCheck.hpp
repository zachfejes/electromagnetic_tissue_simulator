#pragma once

/// @file
/// @brief Checking that a mesh's regions match the names a scenario uses.

#include "ets/core/TetrahedralMesh.hpp"

#include <span>
#include <string>

namespace ets {

/// @brief Checks that a mesh's regions are exactly the ones a scenario names (FR-13).
///
/// Every material name must be a volume region and every boundary name a surface
/// region, and every region must be named (D-35, D-95). Names match exactly and
/// case-sensitively (D-96). When a missing name differs from a region's name only
/// in case, the message suggests it, for example
/// `"Tissue" (did you mean "tissue"?)`; the lists in the error hold the names as
/// given.
///
/// @param mesh The mesh.
/// @param materialNames The materials the scenario assigns, by region name.
/// @param boundaryNames The terminals and boundaries the scenario uses, by region name.
/// @throws InvalidArgumentError if a name appears more than once in the two lists (D-94).
/// @throws ScenarioMismatchError listing every missing name, every name of the wrong
///         kind and every unused region, if there is any (D-92, D-93, D-97).
void checkMeshAgainstScenario(const TetrahedralMesh &mesh,
                              std::span<const std::string> materialNames,
                              std::span<const std::string> boundaryNames);

} // namespace ets
