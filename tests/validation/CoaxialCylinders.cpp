#include "CoaxialCylinders.hpp"

#include "BenchmarkErrors.hpp"
#include "ElectrostaticTestMeshes.hpp"
#include "NestedRefinement.hpp"
#include "RefinementStudy.hpp"
#include "SurfaceProjections.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"

#include <cmath>
#include <filesystem>
#include <map>
#include <numbers>
#include <string>
#include <utility>

namespace ets::test::coax {

namespace {

// V / ln(b/a), in V: the A of φ = −A ln ρ + B.
double strength() { return VOLTAGE / std::log(OUTER_RADIUS / INNER_RADIUS); }

// ρ, the distance from the z axis, in m.
double distanceFromAxis(const Vector3 &position) {
  return std::sqrt((position.x * position.x) + (position.y * position.y));
}

} // namespace

double exactPotential(const Vector3 &position) {
  return strength() * std::log(OUTER_RADIUS / distanceFromAxis(position));
}

Vector3 exactField(const Vector3 &position) {
  const double rho = distanceFromAxis(position);
  const double scale = strength() / (rho * rho);
  return {scale * position.x, scale * position.y, 0.0};
}

double exactCapacitance() {
  return 2.0 * std::numbers::pi * VACUUM_PERMITTIVITY * RELATIVE_PERMITTIVITY * LENGTH /
         std::log(OUTER_RADIUS / INNER_RADIUS);
}

Solved solve(TetrahedralMesh mesh) {
  const MaterialAssignment materials(
      mesh, {dielectric("dielectric", Tensor3::isotropic(RELATIVE_PERMITTIVITY))});
  ElectrostaticSolution solution =
      solveElectrostatics(mesh, materials, STATIC_POINT,
                          {{"inner", FixedPotential{.voltage = VOLTAGE}},
                           {"outer", FixedPotential{.voltage = 0.0}},
                           {"ends", Natural{}}});
  return {std::move(mesh), std::move(solution)};
}

Solved solve(const std::filesystem::path &meshFile) {
  return solve(readMsh(meshFile, LENGTH_SCALE));
}

std::map<std::string, SurfaceProjection> surfaces() {
  const Vector3 axisPoint{.x = 0.0, .y = 0.0, .z = 0.0};
  const Vector3 axisDirection{.x = 0.0, .y = 0.0, .z = 1.0};
  return {{"inner", projectOntoCylinder(axisPoint, axisDirection, INNER_RADIUS)},
          {"outer", projectOntoCylinder(axisPoint, axisDirection, OUTER_RADIUS)}};
}

Errors errorsOf(const Solved &solved) {
  const TetrahedralMesh &mesh = solved.mesh;
  const ElectrostaticSolution &solution = solved.solution;
  return {
      .meanElementSize = meanElementSize(mesh),
      .potential = potentialL2Error(mesh, solution.potential, exactPotential) /
                   l2Norm(mesh, ScalarFunction(exactPotential)),
      .field = fieldL2Error(mesh, solution.electricField, exactField) /
               l2Norm(mesh, VectorFunction(exactField)),
      .capacitance =
          std::abs((solution.surfaceCharges.at("inner") / VOLTAGE) - exactCapacitance()) /
          exactCapacitance(),
      .nodalPotential = maxNodalError(mesh, solution.potential, exactPotential) / VOLTAGE,
  };
}

} // namespace ets::test::coax
