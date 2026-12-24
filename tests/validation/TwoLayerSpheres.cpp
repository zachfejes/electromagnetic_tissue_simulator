#include "TwoLayerSpheres.hpp"

#include "BenchmarkErrors.hpp"
#include "ElectrostaticTestMeshes.hpp"
#include "NestedRefinement.hpp"
#include "RefinementStudy.hpp"
#include "SurfaceProjections.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <cmath>
#include <filesystem>
#include <map>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

namespace ets::test::layers {

namespace {

// S = (1/r₁ − 1/rₘ)/ε₁ + (1/rₘ − 1/r₂)/ε₂, in 1/m.
double seriesSum() {
  return (((1.0 / INNER_RADIUS) - (1.0 / INTERFACE_RADIUS)) / INNER_PERMITTIVITY) +
         (((1.0 / INTERFACE_RADIUS) - (1.0 / OUTER_RADIUS)) / OUTER_PERMITTIVITY);
}

// q = V / S = Q / (4π ε₀), in V·m.
double strength() { return VOLTAGE / seriesSum(); }

double radius(const Vector3 &position) {
  return std::sqrt((position.x * position.x) + (position.y * position.y) +
                   (position.z * position.z));
}

} // namespace

double exactPotential(const Vector3 &position) {
  const double r = radius(position);
  if (r < INTERFACE_RADIUS) {
    return VOLTAGE - ((strength() / INNER_PERMITTIVITY) * ((1.0 / INNER_RADIUS) - (1.0 / r)));
  }
  return (strength() / OUTER_PERMITTIVITY) * ((1.0 / r) - (1.0 / OUTER_RADIUS));
}

Vector3 exactField(const Vector3 &position) {
  const double r = radius(position);
  const double permittivity = r < INTERFACE_RADIUS ? INNER_PERMITTIVITY : OUTER_PERMITTIVITY;
  const double scale = strength() / (permittivity * r * r * r);
  return {scale * position.x, scale * position.y, scale * position.z};
}

double exactCapacitance() { return 4.0 * std::numbers::pi * VACUUM_PERMITTIVITY / seriesSum(); }

Solved solve(TetrahedralMesh mesh) {
  const MaterialAssignment materials(
      mesh, {dielectric("inner-layer", Tensor3::isotropic(INNER_PERMITTIVITY)),
             dielectric("outer-layer", Tensor3::isotropic(OUTER_PERMITTIVITY))});
  // Every surface the octant or its reflection can have; the reflections remove symmetry planes.
  const std::map<std::string, SurfaceCondition> known{{"inner", FixedPotential{.voltage = VOLTAGE}},
                                                      {"outer", FixedPotential{.voltage = 0.0}},
                                                      {"interface", Natural{}},
                                                      {"symmetry-x", Natural{}},
                                                      {"symmetry-y", Natural{}},
                                                      {"symmetry-z", Natural{}}};
  std::map<std::string, SurfaceCondition> conditions;
  for (const Region &region : mesh.regions()) {
    if (region.kind == RegionKind::Surface) {
      const auto condition = known.find(region.name);
      if (condition == known.end()) {
        throw std::invalid_argument("layers::solve: unexpected surface region \"" + region.name +
                                    "\"");
      }
      conditions.insert(*condition);
    }
  }
  ElectrostaticSolution solution = solveElectrostatics(mesh, materials, STATIC_POINT, conditions);
  return {std::move(mesh), std::move(solution)};
}

Solved solve(const std::filesystem::path &meshFile) {
  return solve(readMsh(meshFile, LENGTH_SCALE));
}

std::map<std::string, SurfaceProjection> surfaces() {
  const Vector3 centre{.x = 0.0, .y = 0.0, .z = 0.0};
  return {{"inner", projectOntoSphere(centre, INNER_RADIUS)},
          {"interface", projectOntoSphere(centre, INTERFACE_RADIUS)},
          {"outer", projectOntoSphere(centre, OUTER_RADIUS)}};
}

Errors errorsOf(const Solved &solved) {
  const TetrahedralMesh &mesh = solved.mesh;
  const ElectrostaticSolution &solution = solved.solution;
  const double capacitance = OCTANTS * solution.surfaceCharges.at("inner") / VOLTAGE;
  return {
      .meanElementSize = meanElementSize(mesh),
      .potential = potentialL2Error(mesh, solution.potential, exactPotential) /
                   l2Norm(mesh, ScalarFunction(exactPotential)),
      .field = fieldL2Error(mesh, solution.electricField, exactField) /
               l2Norm(mesh, VectorFunction(exactField)),
      .capacitance = std::abs(capacitance - exactCapacitance()) / exactCapacitance(),
      .nodalPotential = maxNodalError(mesh, solution.potential, exactPotential) / VOLTAGE,
  };
}

} // namespace ets::test::layers
