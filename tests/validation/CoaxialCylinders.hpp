#pragma once

// The coaxial section benchmark (D-143): a dielectric of relative permittivity εᵣ between a
// cylinder of radius a held at V and a coaxial cylinder of radius b > a held at 0 V, cut to a
// length L by two end caps with the natural condition. Its exact solution, written from the
// formulas below and sharing no code with the library, and the solve that the per-PR test and the
// refinement study both make.
//
// Between infinitely long cylinders φ depends on the distance ρ = √(x² + y²) from the axis alone
// and satisfies Laplace's equation, (1/ρ) d/dρ (ρ dφ/dρ) = 0, so φ = A ln ρ + B. The conditions
// φ(a) = V and φ(b) = 0 give
//
//   φ(x) = V ln(b/ρ) / ln(b/a),
//   E(x) = −∇φ = V / ln(b/a) · (x, y, 0) / ρ²,
//   Q    = 2π ε₀ εᵣ L V / ln(b/a)   on the inner cylinder over the length L, −Q on the outer,
//   C    = Q / V = 2π ε₀ εᵣ L / ln(b/a)
//
// (the capacitance of coaxial tubes, e.g. D. J. Griffiths, Introduction to Electrodynamics,
// 4th ed., chapter 2, per unit length in vacuum; with a linear dielectric, ε₀ becomes ε₀εᵣ, §4.4;
// D-143 gives C′ = 2πε / ln(b/a); Griffiths [from memory]). The field is radial, so D · n = 0 on
// the end caps, whose normal is the axis: the natural condition holds there exactly, and the
// section of length L has the infinite cylinders' solution with no fringing. The formulas hold for
// every ρ > 0, so they can be evaluated anywhere on the polyhedral mesh. The rims, where a cylinder
// meets a cap at a right angle, are no singularity: the exact solution is smooth up to them.

#include "NestedRefinement.hpp"
#include "RefinementStudy.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <filesystem>
#include <map>
#include <string>

namespace ets::test::coax {

/// The meshes are written in mm and read with this length scale, in m.
constexpr double LENGTH_SCALE = 1e-3;
/// Radius of the inner cylinder, as in coaxial-section.geo, in m.
constexpr double INNER_RADIUS = 1.0e-3;
/// Radius of the outer cylinder, as in coaxial-section.geo, in m.
constexpr double OUTER_RADIUS = 2.0e-3;
/// Length of the section along the axis, as in coaxial-section.geo, in m.
constexpr double LENGTH = 2.0e-3;
/// Relative permittivity of the dielectric: not 1, so a lost εᵣ shows in C, Q and W.
constexpr double RELATIVE_PERMITTIVITY = 3.0;
/// Potential of the inner cylinder, in V: not 1, so a lost V shows in φ, E, Q and W.
constexpr double VOLTAGE = 2.5;
/// ε₀, in F/m (CODATA 2022 [from memory]), written here rather than taken from the library so the
/// exact solution shares nothing with the code under test.
constexpr double VACUUM_PERMITTIVITY = 8.8541878188e-12;

/// The exact potential φ(x), in V, at a position in m.
double exactPotential(const Vector3 &position);
/// The exact field E(x), in V/m, at a position in m.
Vector3 exactField(const Vector3 &position);
/// The exact capacitance of the section, C = 2π ε₀ εᵣ L / ln(b/a), in F.
double exactCapacitance();

/// A mesh of the section and the solution on it.
struct Solved {
  TetrahedralMesh mesh;           ///< The mesh.
  ElectrostaticSolution solution; ///< "inner" at VOLTAGE, "outer" at 0 V, "ends" `Natural`.
};

/// Solves the benchmark on `mesh`, a mesh of coaxial-section.geo in m or one refined from it.
Solved solve(TetrahedralMesh mesh);

/// Reads `meshFile` (a mesh of coaxial-section.geo) and solves the benchmark on it.
Solved solve(const std::filesystem::path &meshFile);

/// The section's curved surfaces for careful nesting (D-163): "inner" and "outer", each projected
/// onto its exact cylinder about the z axis, of radius INNER_RADIUS or OUTER_RADIUS, in m. The end
/// caps are flat, and a cylinder's projection keeps a point's height along the axis, so a new
/// node on a rim stays on its cap.
std::map<std::string, SurfaceProjection> surfaces();

/// The errors of `solved` against the exact solution.
Errors errorsOf(const Solved &solved);

} // namespace ets::test::coax
