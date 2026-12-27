#pragma once

// The two-layer spheres benchmark (D-144, D-158): two dielectric layers in series between a
// sphere of radius r₁ held at V and a sphere of radius r₂ held at 0 V, meeting at the interface
// r = rₘ, with relative permittivities ε₁ inside it and ε₂ outside. Its exact solution, written
// from the formulas below and sharing no code with the library, and the solve that the per-PR
// test and the refinement study both make, on one octant of the shell (D-165).
//
// In each layer φ depends on r = |x| alone and satisfies Laplace's equation, so φ = Aᵢ/r + Bᵢ.
// The conditions are φ(r₁) = V, φ(r₂) = 0, φ continuous at rₘ, and the normal component of D
// continuous at rₘ (no free charge on the interface): ε₁ A₁ = ε₂ A₂. With
//
//   S = (1/r₁ − 1/rₘ)/ε₁ + (1/rₘ − 1/r₂)/ε₂   and   q = V / S   (so that Q = 4π ε₀ q),
//
//   φ(r) = V − (q/ε₁)(1/r₁ − 1/r)   for r₁ ≤ r ≤ rₘ,
//   φ(r) = (q/ε₂)(1/r − 1/r₂)       for rₘ ≤ r ≤ r₂,
//   E(x) = q / (εᵢ r³) · x           in layer i (E jumps by ε₁/ε₂ across the interface),
//   C    = Q / V = 4π ε₀ / S         (capacitors in series),
//
// (C is D-144's: two spherical capacitors in series; the boundary conditions at a dielectric
// interface are those of D. J. Griffiths, Introduction to Electrodynamics, 4th ed., §4.4 [from
// memory]). The formulas are evaluated by radius anywhere on the polyhedral mesh: between an
// element's flat face and the curved interface the exact field of the other layer applies, in a
// sliver O(h²) thick, which adds a term of order h to the field's L² error, the same order as
// the discretization error, so it changes the error's size a little and its order not at all.
//
// **The octant (D-165).** (a) The geometry, the materials (isotropic, piecewise constant in r)
// and the boundary values (constant on each sphere) are unchanged by the reflections x → −x,
// y → −y and z → −z. The problem's solution is unique, so it has the same symmetry: φ(−x, y, z) =
// φ(x, y, z), and so on. Its derivative normal to each coordinate plane is therefore zero there,
// which is D · n = 0, the `Natural` condition (D-152): the solution on one octant, with `Natural`
// cut planes, is the full solution restricted to it, and the exact formulas above hold unchanged.
// The same holds for the discrete problem on a mesh that is its own mirror image: reflection
// permutes its nodes and leaves its stiffness matrix unchanged, so its unique discrete solution
// is symmetric too, and the equations of the octant's nodes are the octant's own system. (b) The
// octant holds an eighth of every charge and of the energy, so the octant's charge Q/8 is
// compared with C V / 8; the potential, field and their relative errors need no rescaling.
// (c) TwoLayerSpheresTest checks the discrete equivalence: the octant's solve and the solve on
// the full mesh made by reflecting it three times (reflectAcrossPlane) agree to the solver's
// tolerance.

#include "NestedRefinement.hpp"
#include "RefinementStudy.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <filesystem>
#include <map>
#include <string>

namespace ets::test::layers {

/// The meshes are written in mm and read with this length scale, in m.
constexpr double LENGTH_SCALE = 1e-3;
/// Radius of the inner sphere, as in two-layer-octant.geo, in m.
constexpr double INNER_RADIUS = 1.0e-3;
/// Radius of the interface between the layers, as in two-layer-octant.geo, in m.
constexpr double INTERFACE_RADIUS = 1.5e-3;
/// Radius of the outer sphere, as in two-layer-octant.geo, in m.
constexpr double OUTER_RADIUS = 2.0e-3;
/// Relative permittivity of the inner layer.
constexpr double INNER_PERMITTIVITY = 2.0;
/// Relative permittivity of the outer layer: four times the inner one, so E jumps by 4 across
/// the interface, and a layer given the wrong material shows in C.
constexpr double OUTER_PERMITTIVITY = 8.0;
/// Potential of the inner sphere, in V: not 1, so a lost V shows in φ, E, Q and W.
constexpr double VOLTAGE = 2.5;
/// ε₀, in F/m (CODATA 2022 [from memory]), written here rather than taken from the library so the
/// exact solution shares nothing with the code under test.
constexpr double VACUUM_PERMITTIVITY = 8.8541878188e-12;
/// The full shell is this many copies of the octant (D-165 (b)).
constexpr double OCTANTS = 8.0;

/// The exact potential φ(x), in V, at a position in m.
double exactPotential(const Vector3 &position);
/// The exact field E(x), in V/m, at a position in m; the inner layer's for r < rₘ.
Vector3 exactField(const Vector3 &position);
/// The exact capacitance of the full shell, C = 4π ε₀ / S, in F.
double exactCapacitance();

/// A mesh of the octant and the solution on it.
struct Solved {
  TetrahedralMesh mesh;           ///< The mesh.
  ElectrostaticSolution solution; ///< "inner" at VOLTAGE, "outer" at 0 V, the rest `Natural`.
};

/// Solves the benchmark on `mesh`: a mesh of two-layer-octant.geo in m, one refined from it, or
/// the full shell made from one by reflection, whose surface regions are any of "inner",
/// "outer", "interface" and the three symmetry planes ("inner" and "outer" fixed, the others
/// `Natural`).
Solved solve(TetrahedralMesh mesh);

/// Reads `meshFile` (a mesh of two-layer-octant.geo) and solves the benchmark on it.
Solved solve(const std::filesystem::path &meshFile);

/// The octant's curved surfaces for careful nesting (D-163): "inner", "interface" and "outer",
/// each projected onto its exact sphere about the origin, of radius INNER_RADIUS,
/// INTERFACE_RADIUS or OUTER_RADIUS, in m. The cut planes are flat, and a sphere's projection
/// keeps a point on a coordinate plane on it, so they need none.
std::map<std::string, SurfaceProjection> surfaces();

/// The errors of `solved`, a solve on the octant, against the exact solution; its capacitance
/// error compares OCTANTS times the octant's charge over V with exactCapacitance().
Errors errorsOf(const Solved &solved);

} // namespace ets::test::layers
