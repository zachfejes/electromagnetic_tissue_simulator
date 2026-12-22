#include "ets/solvers/ElectrostaticSolver.hpp"

#include "ConnectedGroups.hpp"
#include "ElectrostaticFields.hpp"
#include "FixedNodePotentials.hpp"
#include "ReducedSystem.hpp"
#include "SparseSolve.hpp"
#include "SurfaceCharges.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshScenarioCheck.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <Eigen/SparseCore>

#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ets {

namespace {

// "volume" or "surface", for messages.
std::string kindName(RegionKind kind) { return kind == RegionKind::Volume ? "volume" : "surface"; }

// Throws InvalidArgumentError unless `materials` was made for a mesh with the same regions as
// `mesh`, in the same order, so that region indices mean the same in both.
void requireSameRegions(const TetrahedralMesh &mesh, const MaterialAssignment &materials) {
  if (materials.regions().size() != mesh.regions().size()) {
    throw InvalidArgumentError(
        std::format("solveElectrostatics: the material assignment was made for a different mesh: "
                    "it has {} regions, the mesh has {}",
                    materials.regions().size(), mesh.regions().size()));
  }
  for (std::size_t region = 0; region < mesh.regions().size(); ++region) {
    const Region &theirs = materials.regions()[region];
    const Region &ours = mesh.regions()[region];
    if (theirs.name != ours.name || theirs.kind != ours.kind) {
      throw InvalidArgumentError(
          std::format("solveElectrostatics: the material assignment was made for a different "
                      "mesh: its region {} is \"{}\" ({}), the mesh's is \"{}\" ({})",
                      region, theirs.name, kindName(theirs.kind), ours.name, kindName(ours.kind)));
    }
  }
}

// Checks the names in `conditions` against the mesh's surface regions with the FR-13 rules
// (D-92 to D-97, D-140): throws ScenarioMismatchError for a surface with no condition, a condition
// naming no region, or a condition naming a volume region (the wrong kind).
void requireConditionForEverySurface(const TetrahedralMesh &mesh,
                                     const std::map<std::string, SurfaceCondition> &conditions) {
  // Volume regions are passed as materials so they aren't reported as unused, except those named
  // by a condition, which are then reported as the wrong kind (as MaterialAssignment does for
  // surfaces, D-134).
  std::vector<std::string> volumes;
  volumes.reserve(mesh.regions().size());
  for (const Region &region : mesh.regions()) {
    if (region.kind == RegionKind::Volume && !conditions.contains(region.name)) {
      volumes.push_back(region.name);
    }
  }
  std::vector<std::string> surfaces;
  surfaces.reserve(conditions.size());
  for (const auto &[name, condition] : conditions) {
    surfaces.push_back(name);
  }
  checkMeshAgainstScenario(mesh, volumes, surfaces);
}

// Throws InvalidArgumentError, naming the surface, for a fixed potential that isn't finite.
void requireFiniteVoltages(const std::map<std::string, SurfaceCondition> &conditions) {
  for (const auto &[name, condition] : conditions) {
    const auto *fixedPotential = std::get_if<FixedPotential>(&condition);
    if (fixedPotential != nullptr && !std::isfinite(fixedPotential->voltage)) {
      throw InvalidArgumentError(
          std::format("solveElectrostatics: the voltage of surface \"{}\" must be finite, got {} V",
                      name, fixedPotential->voltage));
    }
  }
}

// The permittivity ε₀εᵣ of each region, in F/m, indexed by RegionIndex; zero for a surface
// region, which has no material. Throws InvalidArgumentError, naming the region, if a volume
// region's relative permittivity isn't symmetric (D-120, D-139): its element matrices would not be
// symmetric, and the LDLT solver needs a symmetric matrix.
std::vector<Tensor3>
regionPermittivities(const TetrahedralMesh &mesh,
                     const std::vector<std::optional<MaterialProperties>> &properties) {
  std::vector<Tensor3> permittivities(properties.size());
  for (std::size_t region = 0; region < properties.size(); ++region) {
    const std::optional<MaterialProperties> &own = properties[region];
    if (!own.has_value()) {
      continue;
    }
    if (!own->relativePermittivity.isSymmetric()) {
      throw InvalidArgumentError(std::format(
          "solveElectrostatics: the relative permittivity of region \"{}\" must be symmetric "
          "(D-120, D-139)",
          mesh.regions()[region].name));
    }
    permittivities[region] = own->permittivity();
  }
  return permittivities;
}

} // namespace

ElectrostaticSolution
solveElectrostatics(const TetrahedralMesh &mesh, const MaterialAssignment &materials,
                    const OperatingPoint &point,
                    const std::map<std::string, SurfaceCondition> &conditions) {
  // Statics uses the materials' static values (D-131, D-139). `!=` also rejects NaN.
  if (point.frequency != 0.0) {
    throw InvalidArgumentError(
        std::format("solveElectrostatics: the operating point's frequency must be 0 Hz, got {} Hz",
                    point.frequency));
  }
  requireSameRegions(mesh, materials);
  requireConditionForEverySurface(mesh, conditions);
  requireFiniteVoltages(conditions);
  const std::vector<std::optional<double>> fixed = detail::fixedNodePotentials(mesh, conditions);
  detail::requireFixedNodeInEveryGroup(mesh, fixed);
  const std::vector<Tensor3> byRegion = regionPermittivities(mesh, materials.evaluate(point));

  // In v1 each element's coefficient ε₀εᵣ is its region's (D-138). Tetrahedra are only in volume
  // regions, and `materials` has the mesh's regions, so each has its material's value.
  std::vector<Tensor3> permittivity;
  permittivity.reserve(mesh.tetrahedra().size());
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    permittivity.push_back(byRegion[tetrahedron.region]);
  }

  const detail::ReducedSystem system = detail::assembleReducedSystem(mesh, permittivity, fixed);
  const Eigen::VectorXd free = detail::solveSymmetricPositiveDefinite(
      system.matrix, system.rightHandSide, "solveElectrostatics");

  ElectrostaticSolution solution{.potential = std::vector<double>(fixed.size()),
                                 .electricField = {},
                                 .displacement = {},
                                 .energy = 0.0,
                                 .surfaceCharges = {}};
  for (std::size_t node = 0; node < fixed.size(); ++node) {
    solution.potential[node] = fixed[node].value_or(0.0);
  }
  for (std::size_t unknown = 0; unknown < system.freeNodes.size(); ++unknown) {
    solution.potential[system.freeNodes[unknown]] = free[static_cast<Eigen::Index>(unknown)];
  }
  detail::addElementFields(mesh, permittivity, solution);
  solution.surfaceCharges = detail::surfaceCharges(mesh, conditions, solution);
  return solution;
}

} // namespace ets
