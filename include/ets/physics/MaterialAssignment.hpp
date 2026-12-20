#pragma once

/// @file
/// @brief Which material fills each volume region of a mesh.

#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/OperatingPoint.hpp"

#include <optional>
#include <span>
#include <vector>

namespace ets {

/// @brief The material filling each volume region of a mesh (D-125, D-134).
///
/// Each volume region is filled by the material of the same name (D-35). Only volume regions are
/// checked: surfaces name terminals and boundaries, which a material assignment knows nothing
/// about.
class MaterialAssignment {
public:
  /// @brief Assigns materials to a mesh's volume regions.
  /// @param mesh The mesh. The assignment keeps a copy of its regions, so the mesh need not
  /// outlive it.
  /// @param materials One material per volume region, each named after its region.
  /// @throws InvalidArgumentError if two materials have the same name.
  /// @throws ScenarioMismatchError listing every material no region has, every material named
  /// after a surface region (as the wrong kind) and every volume region with no material, with the
  /// same rules and messages as `checkMeshAgainstScenario` (D-92 to D-97).
  MaterialAssignment(const TetrahedralMesh &mesh, std::vector<Material> materials);

  /// @brief Every region's material properties at an operating point.
  /// @param point The frequency and temperatures.
  /// @return One entry per region, indexed by `RegionIndex`: the properties of the region's
  /// material for a volume region, evaluated at the region's temperature, and no value for a
  /// surface region.
  /// @throws InvalidArgumentError, with a message starting "operating point: ", if the frequency
  /// is not finite or is negative, if a temperature is not finite or is not positive (naming the
  /// region for a per-region temperature), or if a per-region temperature names anything but a
  /// volume region of the mesh. The point is checked before any material is evaluated.
  /// @throws InvalidArgumentError from `Material::evaluate`, naming the material, if a region's
  /// temperature or the frequency is outside one of its material's tables, or if an evaluated
  /// value is invalid.
  [[nodiscard]] std::vector<std::optional<MaterialProperties>>
  evaluate(const OperatingPoint &point) const;

  /// @brief The regions of the mesh the assignment was made for.
  /// @return A copy of the mesh's regions, indexed by `RegionIndex`, taken when the assignment was
  /// made; a solver compares them with its mesh's regions to check that both belong together.
  [[nodiscard]] std::span<const Region> regions() const noexcept;

private:
  std::vector<Region> regions_;
  std::vector<std::optional<Material>> materials_; ///< By `RegionIndex`; none for a surface.
};

} // namespace ets
