#include "ets/solvers/ElectrostaticSolver.hpp"

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/ScenarioMismatchError.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/PhysicalConstants.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"
#include "ets/solvers/SolverError.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace {

using ets::BoxMeshSpec;
using ets::ElectrostaticSolution;
using ets::FixedPotential;
using ets::InvalidArgumentError;
using ets::Material;
using ets::MaterialAssignment;
using ets::Natural;
using ets::OperatingPoint;
using ets::PropertyModel;
using ets::Region;
using ets::RegionIndex;
using ets::RegionKind;
using ets::ScenarioMismatchError;
using ets::SolverError;
using ets::SurfaceCondition;
using ets::Tensor3;
using ets::TetrahedralMesh;
using ets::Triangle;
using ets::Vector3;
using ::testing::AllOf;
using ::testing::ContainsRegex;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Key;
using ::testing::Pair;
using ::testing::ThrowsMessage;

// A static operating point at room temperature.
const OperatingPoint STATIC_POINT{.frequency = 0.0, .temperature = 293.15};

// The mesh made by `spec` with only the faces in `faces` (of xmin … zmax) kept as surface regions.
// The other faces are dropped, so nothing is imposed on them (D-63) and they act as natural
// boundaries, D · n = 0.
TetrahedralMesh boxWithFaces(const BoxMeshSpec &spec, const std::vector<std::string> &faces) {
  const TetrahedralMesh box = ets::generateBoxMesh(spec);
  std::vector<Region> regions;
  std::map<RegionIndex, RegionIndex> newIndex;
  for (std::size_t old = 0; old < box.regions().size(); ++old) {
    const Region &region = box.regions()[old];
    if (region.kind == RegionKind::Volume || std::ranges::find(faces, region.name) != faces.end()) {
      newIndex[static_cast<RegionIndex>(old)] = static_cast<RegionIndex>(regions.size());
      regions.push_back(region);
    }
  }
  std::vector<ets::Tetrahedron> tetrahedra(box.tetrahedra().begin(), box.tetrahedra().end());
  for (ets::Tetrahedron &tetrahedron : tetrahedra) {
    tetrahedron.region = newIndex.at(tetrahedron.region);
  }
  std::vector<Triangle> triangles;
  for (const Triangle &triangle : box.boundaryTriangles()) {
    if (newIndex.contains(triangle.region)) {
      triangles.push_back({.nodes = triangle.nodes, .region = newIndex.at(triangle.region)});
    }
  }
  return {std::vector<Vector3>(box.nodes().begin(), box.nodes().end()), std::move(tetrahedra),
          std::move(triangles), std::move(regions)};
}

// The mesh made by `spec` with only its zmin and zmax faces kept: plates on the box's bottom and
// top, with natural side faces. A potential that varies only along the box's z axis then satisfies
// every boundary condition with constant-voltage plates.
TetrahedralMesh plateMesh(const BoxMeshSpec &spec) { return boxWithFaces(spec, {"zmin", "zmax"}); }

using Matrix3 = std::array<std::array<double, 3>, 3>;

// The rotation by `angle` (rad) about the unit vector `k`, by Rodrigues' formula
// R = I + sin θ [k]× + (1 − cos θ) [k]×², written out entry by entry.
Matrix3 rotation(const Vector3 &k, double angle) {
  const double s = std::sin(angle);
  const double c = 1.0 - std::cos(angle);
  return {{{1.0 - c * (k.y * k.y + k.z * k.z), -s * k.z + c * k.x * k.y, s * k.y + c * k.x * k.z},
           {s * k.z + c * k.x * k.y, 1.0 - c * (k.x * k.x + k.z * k.z), -s * k.x + c * k.y * k.z},
           {-s * k.y + c * k.x * k.z, s * k.x + c * k.y * k.z, 1.0 - c * (k.x * k.x + k.y * k.y)}}};
}

// R diag(d) Rᵀ, row by row: a symmetric tensor whose principal axes are the columns of R, with
// principal values d.
Tensor3 rotatedDiagonal(const Matrix3 &r, const std::array<double, 3> &d) {
  Tensor3 result{};
  for (std::size_t i = 0; i < 3; ++i) {
    for (std::size_t j = 0; j < 3; ++j) {
      double sum = 0.0;
      for (std::size_t m = 0; m < 3; ++m) {
        sum += r.at(i).at(m) * d.at(m) * r.at(j).at(m);
      }
      result.components.at((3 * i) + j) = sum;
    }
  }
  return result;
}

// The rotation axis used by the tilted plates below: (1, 2, 2) / 3, a unit vector.
constexpr Vector3 TILT_AXIS{1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0};
// The rotation angle used by the tilted plates, in rad: not a multiple of π/2, so no edge of the
// box stays parallel to a coordinate axis.
constexpr double TILT_ANGLE = 0.7;
// The translation applied to the tilted plates after the rotation, in m.
constexpr Vector3 TILT_SHIFT{0.02, -0.01, 0.005};

// Distance of `point` from the plane through `TILT_SHIFT` normal to `normal`, in m: the box's z
// coordinate before it was rotated and translated.
double heightAlong(const Vector3 &normal, const Vector3 &point) {
  return ((point.x - TILT_SHIFT.x) * normal.x) + ((point.y - TILT_SHIFT.y) * normal.y) +
         ((point.z - TILT_SHIFT.z) * normal.z);
}

// The largest acceptable difference, in V, between a computed potential and an exact potential
// that first-order elements represent exactly. Only rounding separates them: the potentials are
// about 1 V, and a direct solve of these small, well-conditioned systems (condition number below
// about 10⁴) loses at most a few digits of double precision's 10⁻¹⁶. The largest difference
// measured in these tests is 1.6 × 10⁻¹⁵ V.
constexpr double EXACT_SOLUTION_TOLERANCE = 1e-12;

// The largest acceptable difference between a component of a computed field (E or D) and of an
// exact field that first-order elements represent exactly, as a fraction of the exact field's
// magnitude. As for EXACT_SOLUTION_TOLERANCE, only rounding separates them: the field is a sum of
// four nodal potentials times basis gradients, so it carries the potentials' relative rounding
// error, amplified a little by the shape of the element. The largest difference measured in
// these tests is 1.5 × 10⁻¹⁵ of the field's magnitude.
constexpr double EXACT_FIELD_TOLERANCE = 1e-12;

// The largest acceptable relative difference between a computed stored energy and an exact one
// that first-order elements represent exactly. The energy is a sum of one positive term per
// tetrahedron, each a product of fields accurate to EXACT_FIELD_TOLERANCE or better, so its
// relative rounding error is about that of the fields; summing positive terms adds at most the
// number of terms (here about 100) times 10⁻¹⁶. The difference measured in these tests is
// 4.3 × 10⁻¹⁶.
constexpr double EXACT_ENERGY_TOLERANCE = 1e-12;

// The largest acceptable relative difference between a computed surface charge and an exact one
// that first-order elements represent exactly. A charge is a sum of nodal reactions, each a sum of
// products of D (accurate to EXACT_FIELD_TOLERANCE or better) with basis gradients and volumes,
// so it carries the same relative rounding error, plus a few roundings per term of the sums. The
// largest difference measured in these tests is 3.4 × 10⁻¹⁶ of the charge.
constexpr double EXACT_CHARGE_TOLERANCE = 1e-12;

// `u` times `factor`.
Vector3 scaled(const Vector3 &u, double factor) {
  return {u.x * factor, u.y * factor, u.z * factor};
}

// Expects every component of `actual` to be within EXACT_FIELD_TOLERANCE × |expected| of
// `expected`'s; `label` names the item in a failure.
void expectVectorNear(const Vector3 &actual, const Vector3 &expected, const std::string &label) {
  const double tolerance =
      EXACT_FIELD_TOLERANCE *
      std::sqrt((expected.x * expected.x) + (expected.y * expected.y) + (expected.z * expected.z));
  EXPECT_NEAR(actual.x, expected.x, tolerance) << label << ", x";
  EXPECT_NEAR(actual.y, expected.y, tolerance) << label << ", y";
  EXPECT_NEAR(actual.z, expected.z, tolerance) << label << ", z";
}

// A material with relative permittivity `permittivity`; σ and μᵣ play no part in electrostatics.
Material dielectric(const std::string &name, const Tensor3 &permittivity) {
  return {name, PropertyModel::constant(Tensor3::isotropic(0.0)),
          PropertyModel::constant(permittivity), PropertyModel::constant(Tensor3::isotropic(1.0))};
}

// A plate of thickness `size` m and cross-section `size` × `size` m, 2 × 2 × 2 cells, with zmin
// and zmax as its only surfaces, filled with region "slab". Interior nodes are unknowns.
TetrahedralMesh cubePlate(double size) {
  return plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = size, .cells = 2}},
      .crossSectionSize = {size, size},
      .crossSectionCells = {2, 2},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
}

// A slab of thickness `thickness` m and cross-section 4 mm × 5 mm, 4 × 3 × 3 cells, filled with
// region "slab", rotated by TILT_ANGLE about TILT_AXIS, shifted by TILT_SHIFT and with its nodes
// perturbed, and with zmin and zmax as its only surfaces: the mesh of the patch test.
TetrahedralMesh tiltedSlab(double thickness) {
  return plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = thickness, .cells = 4}},
      .crossSectionSize = {0.004, 0.005},
      .crossSectionCells = {3, 3},
      .transform = ets::BoxTransform{.rotationAxis = TILT_AXIS,
                                     .rotationAngle = TILT_ANGLE,
                                     .translation = TILT_SHIFT},
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 7},
  });
}

// A tilted, perturbed stack of two layers between plates, as tiltedSlab: "bottom", 2 mm thick,
// under "top", 1 mm thick, each 2 cells thick, with a 4 mm × 4 mm cross-section of 2 × 3 cells.
TetrahedralMesh seriesStack() {
  return plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "bottom", .thickness = 0.002, .cells = 2},
                 {.name = "top", .thickness = 0.001, .cells = 2}},
      .crossSectionSize = {0.004, 0.004},
      .crossSectionCells = {2, 3},
      .transform = ets::BoxTransform{.rotationAxis = TILT_AXIS,
                                     .rotationAngle = TILT_ANGLE,
                                     .translation = TILT_SHIFT},
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 11},
  });
}

// The whole tilted, perturbed slab of tiltedSlab (but node perturbation seed 5) with all six of
// its faces kept as surface regions, xmin … zmax: plates zmin and zmax and four side faces.
TetrahedralMesh tiltedBox() {
  return ets::generateBoxMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.003, .cells = 4}},
      .crossSectionSize = {0.004, 0.005},
      .crossSectionCells = {3, 3},
      .transform = ets::BoxTransform{.rotationAxis = TILT_AXIS,
                                     .rotationAngle = TILT_ANGLE,
                                     .translation = TILT_SHIFT},
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 5},
  });
}

// `mesh` with its surface region `surface` replaced by two: `left`, the triangles whose centroid
// has x below `x` (m), and `right`, the others. They share the nodes along the dividing line.
TetrahedralMesh withSplitSurface(const TetrahedralMesh &mesh, const std::string &surface, double x,
                                 const std::string &left, const std::string &right) {
  std::vector<Region> regions(mesh.regions().begin(), mesh.regions().end());
  const auto split = static_cast<RegionIndex>(std::ranges::find(regions, surface, &Region::name) -
                                              regions.begin());
  regions[split].name = left;
  const auto rightIndex = static_cast<RegionIndex>(regions.size());
  regions.push_back({.name = right, .kind = RegionKind::Surface, .gmshTag = std::nullopt});
  std::vector<Triangle> triangles(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end());
  for (Triangle &triangle : triangles) {
    double centroid = 0.0;
    for (const ets::NodeIndex node : triangle.nodes) {
      centroid += mesh.nodes()[node].x / 3.0;
    }
    if (triangle.region == split && centroid >= x) {
      triangle.region = rightIndex;
    }
  }
  return {std::vector<Vector3>(mesh.nodes().begin(), mesh.nodes().end()),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::move(triangles), std::move(regions)};
}

// `mesh` with each node in the interior of the plane z = `top` (m) moved within that plane by up
// to `shift` (m) in x and in y, a different amount for each node, so the triangles on the plane
// have unequal areas. Nodes on the plane's edges stay put; the plane stays flat.
TetrahedralMesh withTopNodesMovedInPlane(const TetrahedralMesh &mesh, double top, double size,
                                         double shift) {
  std::vector<Vector3> nodes(mesh.nodes().begin(), mesh.nodes().end());
  for (std::size_t node = 0; node < nodes.size(); ++node) {
    Vector3 &p = nodes[node];
    if (p.z == top && p.x > 0.0 && p.x < size && p.y > 0.0 && p.y < size) {
      p.x += shift * std::sin(7.0 * static_cast<double>(node));
      p.y += shift * std::cos(5.0 * static_cast<double>(node));
    }
  }
  return {std::move(nodes),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::vector<Triangle>(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end()),
          std::vector<Region>(mesh.regions().begin(), mesh.regions().end())};
}

// `mesh` with every node rotated by `r` about the origin.
TetrahedralMesh rotatedMesh(const TetrahedralMesh &mesh, const Matrix3 &r) {
  std::vector<Vector3> nodes;
  for (const Vector3 &p : mesh.nodes()) {
    nodes.push_back({(r[0][0] * p.x) + (r[0][1] * p.y) + (r[0][2] * p.z),
                     (r[1][0] * p.x) + (r[1][1] * p.y) + (r[1][2] * p.z),
                     (r[2][0] * p.x) + (r[2][1] * p.y) + (r[2][2] * p.z)});
  }
  return {std::move(nodes),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::vector<Triangle>(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end()),
          std::vector<Region>(mesh.regions().begin(), mesh.regions().end())};
}

// The total area, in m², of the triangles of `mesh` in the surface region named `surface`.
double surfaceArea(const TetrahedralMesh &mesh, const std::string &surface) {
  double area = 0.0;
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (mesh.regions()[triangle.region].name != surface) {
      continue;
    }
    const Vector3 &a = mesh.nodes()[triangle.nodes[0]];
    const Vector3 &b = mesh.nodes()[triangle.nodes[1]];
    const Vector3 &c = mesh.nodes()[triangle.nodes[2]];
    const Vector3 u{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vector3 v{c.x - a.x, c.y - a.y, c.z - a.z};
    const Vector3 n{(u.y * v.z) - (u.z * v.y), (u.z * v.x) - (u.x * v.z),
                    (u.x * v.y) - (u.y * v.x)};
    area += 0.5 * std::sqrt((n.x * n.x) + (n.y * n.y) + (n.z * n.z));
  }
  return area;
}

TEST(ElectrostaticSolver, GivesEveryNodeOnAFixedSurfaceThatSurfacesVoltage) {
  // One cell thick, so every node is on zmin or zmax and there is nothing to solve for.
  const TetrahedralMesh mesh = plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.001, .cells = 1}},
      .crossSectionSize = {0.004, 0.003},
      .crossSectionCells = {2, 2},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(4.0))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 0.25}}, {"zmax", FixedPotential{.voltage = 2.0}}});

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double expected = mesh.nodes()[node].z == 0.0 ? 0.25 : 2.0;
    EXPECT_EQ(solution.potential[node], expected) << "node " << node;
  }
}

TEST(ElectrostaticSolver, ReproducesALinearPotentialExactlyOnATiltedIrregularMesh) {
  // The patch test (D-143): a linear potential is in the space of first-order elements, so the
  // finite element solution must equal it at every node, whatever the element shapes. Plates at
  // 1.5 V (bottom) and −0.5 V (top) of a slab of thickness L tilted by R give
  // φ = 1.5 − 2 h / L, where h is the height along the plate normal n = R e_z. The relative
  // permittivity R diag(2, 3, 5) Rᵀ has n as a principal axis, so ε₀εᵣ∇φ is parallel to n:
  // its divergence is 0 and its normal component on the four side faces (normal to n) is 0, which
  // is the natural condition there. The tensor has off-diagonal entries in mesh coordinates.
  const double thickness = 0.003;
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const Vector3 normal{r[0][2], r[1][2], r[2][2]};
  const TetrahedralMesh mesh = tiltedSlab(thickness);
  const MaterialAssignment materials(mesh,
                                     {dielectric("slab", rotatedDiagonal(r, {2.0, 3.0, 5.0}))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 1.5}}, {"zmax", FixedPotential{.voltage = -0.5}}});

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double expected = 1.5 - (2.0 * heightAlong(normal, mesh.nodes()[node]) / thickness);
    EXPECT_NEAR(solution.potential[node], expected, EXACT_SOLUTION_TOLERANCE) << "node " << node;
  }
}

TEST(ElectrostaticSolver, GivesTheElectricFieldOfEachTetrahedron) {
  // The patch test's potential φ = 1.5 − 2 h / L, with h the height along the plate normal n, has
  // the uniform field E = −∇φ = (2 / L) n, which first-order elements represent exactly: every
  // tetrahedron, whatever its shape, must have it.
  const double thickness = 0.003;
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const Vector3 normal{r[0][2], r[1][2], r[2][2]};
  const TetrahedralMesh mesh = tiltedSlab(thickness);
  const MaterialAssignment materials(mesh,
                                     {dielectric("slab", rotatedDiagonal(r, {2.0, 3.0, 5.0}))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 1.5}}, {"zmax", FixedPotential{.voltage = -0.5}}});

  const Vector3 expected = scaled(normal, 2.0 / thickness);
  ASSERT_EQ(solution.electricField.size(), mesh.tetrahedra().size());
  for (std::size_t element = 0; element < mesh.tetrahedra().size(); ++element) {
    expectVectorNear(solution.electricField[element], expected,
                     "tetrahedron " + std::to_string(element));
  }
}

TEST(ElectrostaticSolver, GivesTheDisplacementOfEachTetrahedronFromItsPermittivityTensor) {
  // One cell thick, so every node is on a plate and the potential is fixed everywhere: 0.25 V at
  // z = 0 and 2 V at z = 1 mm, so E = (0, 0, −1750) V/m in every tetrahedron, whatever the
  // material. The relative permittivity has principal axes tilted away from z, so
  // D = ε₀ εᵣ E = ε₀ E_z (εᵣ_xz, εᵣ_yz, εᵣ_zz) is not parallel to E: its x and y components test
  // that the whole tensor is applied, not just its zz entry or a scalar.
  const TetrahedralMesh mesh = plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.001, .cells = 1}},
      .crossSectionSize = {0.004, 0.003},
      .crossSectionCells = {2, 2},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
  const Tensor3 permittivity = rotatedDiagonal(rotation(TILT_AXIS, TILT_ANGLE), {2.0, 3.0, 5.0});
  const MaterialAssignment materials(mesh, {dielectric("slab", permittivity)});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 0.25}}, {"zmax", FixedPotential{.voltage = 2.0}}});

  const double field = -1750.0; // E_z, V/m
  const std::array<double, 9> &t = permittivity.components;
  const Vector3 expected = scaled({t[2], t[5], t[8]}, ets::VACUUM_PERMITTIVITY * field);
  ASSERT_EQ(solution.displacement.size(), mesh.tetrahedra().size());
  for (std::size_t element = 0; element < mesh.tetrahedra().size(); ++element) {
    expectVectorNear(solution.displacement[element], expected,
                     "tetrahedron " + std::to_string(element));
  }
}

TEST(ElectrostaticSolver, GivesEachLayerOfASeriesDielectricItsOwnPermittivity) {
  // Two layers between plates: the normal displacement D = ε₀ εₙₙ g is the same in both, where
  // g is the potential gradient along the normal n and εₙₙ = nᵀεᵣn the layer's principal value
  // along n, so g₁ εₙₙ₁ = g₂ εₙₙ₂ and g₁ t₁ + g₂ t₂ = V₁ − V₀ fix the piecewise linear potential.
  // With εₙₙ = 5 and 20 and thicknesses 2 mm and 1 mm, g₁ = 4 g₂ and 9 mm × g₂ = −3 V across the
  // stack (3 V at the bottom, 0 V at the top), so g₂ = −1/3 V/mm, g₁ = −4/3 V/mm and the
  // interface is at 1/3 V. The interface is a face of the mesh, so first-order elements represent
  // this potential exactly. The two layers' tangential principal values differ and play no part.
  const double bottomThickness = 0.002;
  const double bottomGradient = -4.0 / 3.0 * 1000.0; // V/m
  const double topGradient = -1.0 / 3.0 * 1000.0;    // V/m
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const Vector3 normal{r[0][2], r[1][2], r[2][2]};
  const TetrahedralMesh mesh = seriesStack();
  const MaterialAssignment materials(mesh,
                                     {dielectric("bottom", rotatedDiagonal(r, {2.0, 3.0, 5.0})),
                                      dielectric("top", rotatedDiagonal(r, {7.0, 1.0, 20.0}))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 3.0}}, {"zmax", FixedPotential{.voltage = 0.0}}});

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double height = heightAlong(normal, mesh.nodes()[node]);
    const double expected =
        height <= bottomThickness
            ? 3.0 + (bottomGradient * height)
            : 3.0 + (bottomGradient * bottomThickness) + (topGradient * (height - bottomThickness));
    EXPECT_NEAR(solution.potential[node], expected, EXACT_SOLUTION_TOLERANCE) << "node " << node;
  }
}

TEST(ElectrostaticSolver, GivesEachLayerOfASeriesDielectricItsOwnFieldAndTheSameDisplacement) {
  // The two-layer stack of GivesEachLayerOfASeriesDielectricItsOwnPermittivity: the potential
  // falls by 4/3 V/mm in the bottom layer (εₙₙ = 5) and by 1/3 V/mm in the top one (εₙₙ = 20)
  // along the plate normal n, so E = (4000/3 V/m) n in every bottom tetrahedron and
  // (1000/3 V/m) n in every top one. The normal displacement is continuous across the interface,
  // with no free charge on it: D = ε₀ × 5 × 4000/3 n = ε₀ × 20 × 1000/3 n = (20000/3 V/m) ε₀ n in
  // both layers. n is a principal axis of both tensors, so D is parallel to n.
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const Vector3 normal{r[0][2], r[1][2], r[2][2]};
  const TetrahedralMesh mesh = seriesStack();
  const MaterialAssignment materials(mesh,
                                     {dielectric("bottom", rotatedDiagonal(r, {2.0, 3.0, 5.0})),
                                      dielectric("top", rotatedDiagonal(r, {7.0, 1.0, 20.0}))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 3.0}}, {"zmax", FixedPotential{.voltage = 0.0}}});

  const Vector3 bottomField = scaled(normal, 4000.0 / 3.0);
  const Vector3 topField = scaled(normal, 1000.0 / 3.0);
  const Vector3 displacement = scaled(normal, ets::VACUUM_PERMITTIVITY * 20000.0 / 3.0);
  ASSERT_EQ(solution.electricField.size(), mesh.tetrahedra().size());
  ASSERT_EQ(solution.displacement.size(), mesh.tetrahedra().size());
  for (std::size_t element = 0; element < mesh.tetrahedra().size(); ++element) {
    const std::string &layer = mesh.regions()[mesh.tetrahedra()[element].region].name;
    const std::string label = layer + " tetrahedron " + std::to_string(element);
    expectVectorNear(solution.electricField[element], layer == "bottom" ? bottomField : topField,
                     label);
    expectVectorNear(solution.displacement[element], displacement, label);
  }
}

TEST(ElectrostaticSolver, GivesTheStoredEnergyOfASeriesCapacitor) {
  // The two-layer stack of GivesEachLayerOfASeriesDielectricItsOwnPermittivity is a parallel-plate
  // capacitor with two dielectrics in series. Its capacitance is C = ε₀ A / (t₁/ε₁ + t₂/ε₂), with
  // plate area A = 4 mm × 4 mm, t₁ = 2 mm, ε₁ = 5 (the bottom layer's principal value along the
  // plate normal) and t₂ = 1 mm, ε₂ = 20, so with 3 V across it the stored energy is
  // W = ½ C V² (Jackson, Classical Electrodynamics, §1.11). The field has no fringe: it is uniform
  // in each layer, which first-order elements represent exactly, so W is exact up to rounding.
  // The node perturbation keeps the outer faces and the interface flat, so the layer volumes are
  // A t₁ and A t₂.
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const TetrahedralMesh mesh = seriesStack();
  const MaterialAssignment materials(mesh,
                                     {dielectric("bottom", rotatedDiagonal(r, {2.0, 3.0, 5.0})),
                                      dielectric("top", rotatedDiagonal(r, {7.0, 1.0, 20.0}))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 3.0}}, {"zmax", FixedPotential{.voltage = 0.0}}});

  const double area = 0.004 * 0.004; // m²
  const double capacitance =
      ets::VACUUM_PERMITTIVITY * area / ((0.002 / 5.0) + (0.001 / 20.0)); // F
  const double expected = 0.5 * capacitance * 3.0 * 3.0;                  // J
  EXPECT_NEAR(solution.energy, expected, EXACT_ENERGY_TOLERANCE * expected);
}

TEST(ElectrostaticSolver, ImposesNothingOnNaturalOuterSurfaces) {
  // The patch test of ReproducesALinearPotentialExactlyOnATiltedIrregularMesh, but with the four
  // side faces kept as surface regions with Natural conditions instead of dropped: the linear
  // potential has D · n = 0 on them, so it is still the exact solution. The edge nodes where a side
  // meets a plate take the plate's voltage.
  const double thickness = 0.003;
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const Vector3 normal{r[0][2], r[1][2], r[2][2]};
  const TetrahedralMesh mesh = tiltedBox();
  const MaterialAssignment materials(mesh,
                                     {dielectric("slab", rotatedDiagonal(r, {2.0, 3.0, 5.0}))});

  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                               {{"zmin", FixedPotential{.voltage = 1.5}},
                                {"zmax", FixedPotential{.voltage = -0.5}},
                                {"xmin", Natural{}},
                                {"xmax", Natural{}},
                                {"ymin", Natural{}},
                                {"ymax", Natural{}}});

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double expected = 1.5 - (2.0 * heightAlong(normal, mesh.nodes()[node]) / thickness);
    EXPECT_NEAR(solution.potential[node], expected, EXACT_SOLUTION_TOLERANCE) << "node " << node;
  }
}

// `mesh` with a new surface region `name` made of every face of a tetrahedron in region
// `volume` whose three nodes all have z = `height` (m): an interior surface where the layers of an
// untilted box meet. The box generator keeps layer interfaces exactly flat (D-82).
TetrahedralMesh withInteriorSurface(const TetrahedralMesh &mesh, const std::string &volume,
                                    double height, const std::string &name) {
  std::vector<Region> regions(mesh.regions().begin(), mesh.regions().end());
  const auto surfaceIndex = static_cast<RegionIndex>(regions.size());
  regions.push_back({.name = name, .kind = RegionKind::Surface, .gmshTag = std::nullopt});
  std::vector<Triangle> triangles(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end());
  for (const ets::Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    if (mesh.regions()[tetrahedron.region].name != volume) {
      continue;
    }
    for (std::size_t left = 0; left < 4; ++left) {
      std::array<ets::NodeIndex, 3> face{};
      std::size_t corner = 0;
      for (std::size_t other = 0; other < 4; ++other) {
        if (other != left) {
          face.at(corner++) = tetrahedron.nodes.at(other);
        }
      }
      if (std::ranges::all_of(
              face, [&](ets::NodeIndex node) { return mesh.nodes()[node].z == height; })) {
        triangles.push_back({.nodes = face, .region = surfaceIndex});
      }
    }
  }
  return {std::vector<Vector3>(mesh.nodes().begin(), mesh.nodes().end()),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::move(triangles), std::move(regions)};
}

TEST(ElectrostaticSolver, GivesEachPlateOfAParallelPlateCapacitorItsCharge) {
  // The patch test with Natural side faces: a parallel-plate capacitor with a uniform field and no
  // fringe, so its capacitance is exactly C = ε₀ εₙₙ A / L (Jackson, Classical Electrodynamics,
  // §1.11), with plate area A = 4 mm × 5 mm, thickness L = 3 mm and εₙₙ = 5 the permittivity's
  // principal value along the plate normal. With 1.5 V on the bottom plate and −0.5 V on the top
  // one, the bottom plate carries Q = C × 2 V and the top one −Q. Natural surfaces carry no
  // charge and have no entry. Neither plate is at 1 V or 0 V, so a charge read as a capacitance,
  // or one that assumes a grounded plate, would show.
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const TetrahedralMesh mesh = tiltedBox();
  const MaterialAssignment materials(mesh,
                                     {dielectric("slab", rotatedDiagonal(r, {2.0, 3.0, 5.0}))});

  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                               {{"zmin", FixedPotential{.voltage = 1.5}},
                                {"zmax", FixedPotential{.voltage = -0.5}},
                                {"xmin", Natural{}},
                                {"xmax", Natural{}},
                                {"ymin", Natural{}},
                                {"ymax", Natural{}}});

  const double capacitance = ets::VACUUM_PERMITTIVITY * 5.0 * (0.004 * 0.005) / 0.003; // F
  const double charge = capacitance * 2.0;                                             // C
  ASSERT_THAT(solution.surfaceCharges, ElementsAre(Key("zmax"), Key("zmin")));
  EXPECT_NEAR(solution.surfaceCharges.at("zmin"), charge, EXACT_CHARGE_TOLERANCE * charge);
  EXPECT_NEAR(solution.surfaceCharges.at("zmax"), -charge, EXACT_CHARGE_TOLERANCE * charge);
}

TEST(ElectrostaticSolver, SharesTheChargeOfNodesOnTwoSurfacesByArea) {
  // The top plate of a parallel-plate capacitor split into two surfaces, both at 0 V, which share
  // the nodes along the dividing line. The field is uniform, so the surface charge density
  // σ = −D · n is the same everywhere on the plate and each part carries σ times its own area
  // (D-156): a node's charge is shared between the surfaces in proportion to their area around it,
  // here one triangle on one side and two on the other where the line meets the plate's edge.
  // The plate is 4 mm × 4 mm, 2 mm from the bottom plate at 3 V, with εᵣ = 4 and the dividing line
  // near x = 2 mm. Interior nodes are perturbed, and so are the top plate's nodes within its plane
  // (by up to a quarter of the 1 mm cell), so its triangles have unequal areas and a share by
  // number of triangles would differ from one by area. The whole mesh is then rotated so that the
  // plate's normal has three non-zero components; with εᵣ isotropic the charges are unchanged. The
  // potential stays exactly linear.
  const TetrahedralMesh mesh = rotatedMesh(
      withSplitSurface(withTopNodesMovedInPlane(
                           plateMesh(BoxMeshSpec{
                               .minCorner = {0.0, 0.0, 0.0},
                               .layerAxis = ets::Axis::Z,
                               .layers = {{.name = "slab", .thickness = 0.002, .cells = 2}},
                               .crossSectionSize = {0.004, 0.004},
                               .crossSectionCells = {4, 4},
                               .transform = std::nullopt,
                               .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 9},
                           }),
                           0.002, 0.004, 0.00025),
                       "zmax", 0.002, "topLeft", "topRight"),
      rotation(TILT_AXIS, TILT_ANGLE));
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(4.0))});

  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                               {{"zmin", FixedPotential{.voltage = 3.0}},
                                {"topLeft", FixedPotential{.voltage = 0.0}},
                                {"topRight", FixedPotential{.voltage = 0.0}}});

  const double density = -ets::VACUUM_PERMITTIVITY * 4.0 * 3.0 / 0.002; // σ on the top, C/m²
  ASSERT_THAT(solution.surfaceCharges, ElementsAre(Key("topLeft"), Key("topRight"), Key("zmin")));
  for (const std::string surface : {"topLeft", "topRight"}) {
    const double expected = density * surfaceArea(mesh, surface);
    EXPECT_NEAR(solution.surfaceCharges.at(surface), expected,
                EXACT_CHARGE_TOLERANCE * std::abs(expected))
        << surface;
  }
}

TEST(ElectrostaticSolver, GivesChargesThatBalanceAndAccountForTheStoredEnergy) {
  // Two identities that hold for any solve, not just one with an exact answer (D-141, D-156):
  // - the charges sum to zero, since every flux line that leaves one plate ends on the other
  //   (the sides are Natural): Σ (Kφ)ᵢ over all nodes is 0 because K's rows sum to 0, and the
  //   reactions at free nodes are 0;
  // - the stored energy W = ½ φᵀKφ = ½ Σ Qₛ Vₛ, since φᵢ = Vₛ on surface s and (Kφ)ᵢ = 0 at free
  //   nodes.
  // The permittivity's principal axes are tilted away from the plate normal, so the natural
  // condition on the sides bends the field: the solution is not the patch test's.
  const TetrahedralMesh mesh = tiltedBox();
  const MaterialAssignment materials(
      mesh, {dielectric("slab", rotatedDiagonal(rotation({1.0, 0.0, 0.0}, 0.5), {2.0, 7.0, 3.0}))});

  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                               {{"zmin", FixedPotential{.voltage = 1.5}},
                                {"zmax", FixedPotential{.voltage = -0.5}},
                                {"xmin", Natural{}},
                                {"xmax", Natural{}},
                                {"ymin", Natural{}},
                                {"ymax", Natural{}}});

  // The field really is non-uniform: its z component differs between tetrahedra by over 10%.
  const auto [weakest, strongest] = std::ranges::minmax(
      solution.electricField | std::views::transform([](const Vector3 &e) { return e.z; }));
  ASSERT_GT(strongest - weakest, 0.1 * std::abs(strongest));
  const double bottom = solution.surfaceCharges.at("zmin");
  const double top = solution.surfaceCharges.at("zmax");
  EXPECT_NEAR(bottom + top, 0.0, EXACT_CHARGE_TOLERANCE * std::abs(bottom));
  const double energy = 0.5 * ((bottom * 1.5) + (top * -0.5));
  EXPECT_NEAR(solution.energy, energy, EXACT_ENERGY_TOLERANCE * energy);
}

// The bending capacitor of GivesChargesThatBalanceAndAccountForTheStoredEnergy: the tilted box
// with a permittivity whose principal axes are tilted away from the plate normal, the plates at
// `bottom` and `top` (V) and Natural sides.
ElectrostaticSolution solveBendingCapacitor(double bottom, double top) {
  const TetrahedralMesh mesh = tiltedBox();
  const MaterialAssignment materials(
      mesh, {dielectric("slab", rotatedDiagonal(rotation({1.0, 0.0, 0.0}, 0.5), {2.0, 7.0, 3.0}))});
  return ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                                  {{"zmin", FixedPotential{.voltage = bottom}},
                                   {"zmax", FixedPotential{.voltage = top}},
                                   {"xmin", Natural{}},
                                   {"xmax", Natural{}},
                                   {"ymin", Natural{}},
                                   {"ymax", Natural{}}});
}

// The largest acceptable difference between a value of one solve and the corresponding value of
// another whose fixed voltages are scaled or shifted, relative to the largest magnitude of that
// quantity. The two solves share the matrix and differ only by rounding in the right-hand side and
// the solve, so they agree to a small multiple of the matrix's condition number times machine
// epsilon. The largest difference measured is 1.5 × 10⁻¹⁵ for scaled voltages and 1.4 × 10⁻¹⁴
// for shifted ones, whose fields come from potentials about 11 V that differ by about 2 V, so
// they lose about a digit to cancellation.
constexpr double RELATED_SOLVE_TOLERANCE = 1e-12;

// The largest magnitude of the components of `vectors`.
double largestComponent(const std::vector<Vector3> &vectors) {
  double largest = 0.0;
  for (const Vector3 &v : vectors) {
    largest = std::max({largest, std::abs(v.x), std::abs(v.y), std::abs(v.z)});
  }
  return largest;
}

// Expects `actual` to equal `expected` component by component, to RELATED_SOLVE_TOLERANCE of
// `scale`.
void expectFieldsNear(const std::vector<Vector3> &actual, const std::vector<Vector3> &expected,
                      double scale, const std::string &label) {
  ASSERT_EQ(actual.size(), expected.size()) << label;
  for (std::size_t index = 0; index < actual.size(); ++index) {
    EXPECT_NEAR(actual[index].x, expected[index].x, RELATED_SOLVE_TOLERANCE * scale)
        << label << index;
    EXPECT_NEAR(actual[index].y, expected[index].y, RELATED_SOLVE_TOLERANCE * scale)
        << label << index;
    EXPECT_NEAR(actual[index].z, expected[index].z, RELATED_SOLVE_TOLERANCE * scale)
        << label << index;
  }
}

class ElectrostaticSolverScaling : public ::testing::TestWithParam<double> {};

TEST_P(ElectrostaticSolverScaling, ScalesEveryResultWithTheVoltages) {
  // The problem is linear: scaling every fixed voltage by α scales φ, E, D and the surface charges
  // by α and the energy by α². α spans 18 orders of magnitude and both signs, so a hidden absolute
  // threshold (a value treated as zero below some size) or a sign error in the charges would show.
  // The negative α are drives of the opposite polarity, which must give charges of the opposite
  // sign through the same capacitance.
  const double alpha = GetParam();
  const ElectrostaticSolution base = solveBendingCapacitor(1.5, -0.5);

  const ElectrostaticSolution scaledSolution = solveBendingCapacitor(alpha * 1.5, alpha * -0.5);

  const double size = std::abs(alpha);
  ASSERT_EQ(scaledSolution.potential.size(), base.potential.size());
  for (std::size_t node = 0; node < base.potential.size(); ++node) {
    EXPECT_NEAR(scaledSolution.potential[node], alpha * base.potential[node],
                RELATED_SOLVE_TOLERANCE * size * 1.5)
        << "node " << node;
  }
  std::vector<Vector3> field;
  std::vector<Vector3> displacement;
  for (std::size_t index = 0; index < base.electricField.size(); ++index) {
    field.push_back(scaled(base.electricField[index], alpha));
    displacement.push_back(scaled(base.displacement[index], alpha));
  }
  expectFieldsNear(scaledSolution.electricField, field, size * largestComponent(base.electricField),
                   "E ");
  expectFieldsNear(scaledSolution.displacement, displacement,
                   size * largestComponent(base.displacement), "D ");
  ASSERT_THAT(scaledSolution.surfaceCharges, ElementsAre(Key("zmax"), Key("zmin")));
  for (const auto &[surface, charge] : base.surfaceCharges) {
    EXPECT_NEAR(scaledSolution.surfaceCharges.at(surface), alpha * charge,
                RELATED_SOLVE_TOLERANCE * size * std::abs(charge))
        << surface;
  }
  EXPECT_NEAR(scaledSolution.energy, alpha * alpha * base.energy,
              RELATED_SOLVE_TOLERANCE * alpha * alpha * base.energy);
}

INSTANTIATE_TEST_SUITE_P(AcrossMagnitudesAndSigns, ElectrostaticSolverScaling,
                         ::testing::Values(1e-9, 1e-3, 1e3, 1e9, -1.0, -1e9));

TEST(ElectrostaticSolver, LeavesFieldsAndChargesUnchangedWhenEveryVoltageIsShifted) {
  // Adding the same voltage to every fixed surface adds it to φ everywhere and changes nothing
  // physical: E, D, the charges and the energy stay the same. Neither plate is at 0 V after the
  // shift, so a charge or energy computed relative to an assumed ground would show.
  const ElectrostaticSolution base = solveBendingCapacitor(1.5, -0.5);

  const ElectrostaticSolution shifted = solveBendingCapacitor(11.5, 9.5);

  ASSERT_EQ(shifted.potential.size(), base.potential.size());
  for (std::size_t node = 0; node < base.potential.size(); ++node) {
    EXPECT_NEAR(shifted.potential[node], base.potential[node] + 10.0,
                RELATED_SOLVE_TOLERANCE * 11.5)
        << "node " << node;
  }
  expectFieldsNear(shifted.electricField, base.electricField, largestComponent(base.electricField),
                   "E ");
  expectFieldsNear(shifted.displacement, base.displacement, largestComponent(base.displacement),
                   "D ");
  ASSERT_THAT(shifted.surfaceCharges, ElementsAre(Key("zmax"), Key("zmin")));
  for (const auto &[surface, charge] : base.surfaceCharges) {
    EXPECT_NEAR(shifted.surfaceCharges.at(surface), charge,
                RELATED_SOLVE_TOLERANCE * std::abs(charge))
        << surface;
  }
  EXPECT_NEAR(shifted.energy, base.energy, RELATED_SOLVE_TOLERANCE * base.energy);
}

TEST(ElectrostaticSolver, ImposesNothingOnANaturalInteriorSurface) {
  // Two layers in series, εᵣ = 5 below (2 mm) and 20 above (1 mm), plates at 3 V and 0 V, natural
  // sides: as in GivesEachLayerOfASeriesDielectricItsOwnPermittivity, φ falls by 4/3 V/mm in the
  // lower layer and 1/3 V/mm in the upper one, 1/3 V at the interface. The interface is also a
  // surface region with a Natural condition, which must change nothing: D · n stays continuous
  // across it.
  const double bottomThickness = 0.002;
  const TetrahedralMesh mesh = withInteriorSurface(
      ets::generateBoxMesh(BoxMeshSpec{
          .minCorner = {0.0, 0.0, 0.0},
          .layerAxis = ets::Axis::Z,
          .layers = {{.name = "bottom", .thickness = bottomThickness, .cells = 2},
                     {.name = "top", .thickness = 0.001, .cells = 2}},
          .crossSectionSize = {0.004, 0.004},
          .crossSectionCells = {3, 2},
          .transform = std::nullopt,
          .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 13},
      }),
      "bottom", bottomThickness, "interface");
  // 3 × 2 cells, each face split into 2 triangles: the interface really is a surface region.
  ASSERT_EQ(std::ranges::count_if(mesh.boundaryTriangles(),
                                  [&](const Triangle &triangle) {
                                    return mesh.regions()[triangle.region].name == "interface";
                                  }),
            12);
  const MaterialAssignment materials(mesh, {dielectric("bottom", Tensor3::isotropic(5.0)),
                                            dielectric("top", Tensor3::isotropic(20.0))});

  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                               {{"zmin", FixedPotential{.voltage = 3.0}},
                                {"zmax", FixedPotential{.voltage = 0.0}},
                                {"xmin", Natural{}},
                                {"xmax", Natural{}},
                                {"ymin", Natural{}},
                                {"ymax", Natural{}},
                                {"interface", Natural{}}});

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double z = mesh.nodes()[node].z;
    const double expected =
        z <= bottomThickness ? 3.0 - (z * 4000.0 / 3.0) : (0.003 - z) * 1000.0 / 3.0;
    EXPECT_NEAR(solution.potential[node], expected, EXACT_SOLUTION_TOLERANCE) << "node " << node;
  }
}

TEST(ElectrostaticSolver, AcceptsSurfacesThatShareNodesAndHaveTheSameVoltage) {
  // Neighbouring faces of a box share their edge nodes. With every face at 1.5 V the potential is
  // 1.5 V everywhere, inside too.
  const TetrahedralMesh mesh = ets::generateBoxMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.01, .cells = 3}},
      .crossSectionSize = {0.01, 0.01},
      .crossSectionCells = {3, 3},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});
  std::map<std::string, SurfaceCondition> conditions;
  for (const char *face : {"xmin", "xmax", "ymin", "ymax", "zmin", "zmax"}) {
    conditions.emplace(face, FixedPotential{.voltage = 1.5});
  }

  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT, conditions);

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    EXPECT_NEAR(solution.potential[node], 1.5, EXACT_SOLUTION_TOLERANCE) << "node " << node;
  }
}

// The largest acceptable difference, in V, between a computed potential and an exact potential
// that first-order elements represent exactly, when the materials differ by a factor of 10⁷.
// Rounding still separates them, but the error in φ grows with the matrix's condition number κ,
// which the contrast raises about 10⁷-fold: κ u ‖φ‖ ≲ 10⁹ × 10⁻¹⁶ × 1 V ≈ 10⁻⁷ V at worst. The
// largest difference measured is 7.3 × 10⁻¹⁰ V. It is a uniform shift of the high-permittivity
// core's potential: every core and interface node is off by the same 7.3 × 10⁻¹⁰ V, and the error
// in each air gap falls linearly to 0 at its plate. The core's level is set only through the air
// gaps, whose matrix entries are 10⁷ times smaller than the core's, so rounding of relative size u
// in the core's entries moves it by about u × 10⁷ × 0.5 V ≈ 10⁻⁹ V; the field inside the core is
// unaffected.
constexpr double HIGH_CONTRAST_TOLERANCE = 1e-8;

TEST(ElectrostaticSolverAccuracy, AcceptsAnAccurateSolveWithHighMaterialContrast) {
  // Tissue reaches εᵣ ≈ 10⁷ beside air (εᵣ = 1). A core of εᵣ = 10⁷ between two air gaps, each
  // 1 mm, with the plates at 1 V and 0 V: the matrix entries of the core are 10⁷ times those of the
  // gaps, which alone couple the plates to the unknowns, so ‖b‖ is about 10⁻⁷ ‖K‖. Rounding leaves
  // a residual of about 10⁻¹⁶ ‖K‖‖φ‖, so ‖b − Kφ‖ / ‖b‖ is about 10⁻⁹, while the backward error,
  // which also scales by ‖K‖‖φ‖, stays near 10⁻¹⁶ (D-144). The solve must be accepted and match
  // the series solution: with gradients g ∝ 1/εᵣ, the core takes 1 mm × 10⁻⁷ / (2 mm + 1 mm ×
  // 10⁻⁷) of the voltage, so φ falls by (1 − δ)/2 across each gap, δ = 10⁻⁷ / (2 + 10⁻⁷).
  const double gap = 0.001;
  const double coreVoltage = 1e-7 / (2.0 + 1e-7); // V, the drop across the core
  const double gapVoltage = (1.0 - coreVoltage) / 2.0;
  const Matrix3 r = rotation(TILT_AXIS, TILT_ANGLE);
  const Vector3 normal{r[0][2], r[1][2], r[2][2]};
  const TetrahedralMesh mesh = plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "lowerAir", .thickness = gap, .cells = 2},
                 {.name = "tissue", .thickness = gap, .cells = 2},
                 {.name = "upperAir", .thickness = gap, .cells = 2}},
      .crossSectionSize = {0.003, 0.003},
      .crossSectionCells = {2, 2},
      .transform = ets::BoxTransform{.rotationAxis = TILT_AXIS,
                                     .rotationAngle = TILT_ANGLE,
                                     .translation = TILT_SHIFT},
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 3},
  });
  const MaterialAssignment materials(mesh, {dielectric("lowerAir", Tensor3::isotropic(1.0)),
                                            dielectric("tissue", Tensor3::isotropic(1e7)),
                                            dielectric("upperAir", Tensor3::isotropic(1.0))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 1.0}}, {"zmax", FixedPotential{.voltage = 0.0}}});

  ASSERT_EQ(solution.potential.size(), mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double height = heightAlong(normal, mesh.nodes()[node]);
    double expected = 0.0;
    if (height <= gap) {
      expected = 1.0 - (gapVoltage * height / gap);
    } else if (height <= 2.0 * gap) {
      expected = 1.0 - gapVoltage - (coreVoltage * (height - gap) / gap);
    } else {
      expected = gapVoltage * (3.0 * gap - height) / gap;
    }
    EXPECT_NEAR(solution.potential[node], expected, HIGH_CONTRAST_TOLERANCE) << "node " << node;
  }
}

TEST(ElectrostaticSolverAccuracy, GivesZeroPotentialWhenEverySurfaceIsGrounded) {
  // b = 0, so the exact answer is φ = 0 and the backward error's denominator ‖K‖‖φ‖ + ‖b‖ is 0;
  // the backward error is then defined as 0 (D-144), so the solve succeeds.
  const TetrahedralMesh mesh = cubePlate(0.01);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 0.0}}, {"zmax", FixedPotential{.voltage = 0.0}}});

  EXPECT_THAT(solution.potential, ::testing::Each(0.0));
  EXPECT_EQ(solution.potential.size(), mesh.nodes().size());
}

TEST(ElectrostaticSolver, GivesZeroChargeOnEveryFixedSurfaceWhenAllAreGrounded) {
  // With every surface at 0 V there is no field, so no surface carries charge; each
  // FixedPotential surface still has an entry.
  const TetrahedralMesh mesh = cubePlate(0.01);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  const ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"zmin", FixedPotential{.voltage = 0.0}}, {"zmax", FixedPotential{.voltage = 0.0}}});

  EXPECT_THAT(solution.surfaceCharges, ElementsAre(Pair("zmax", 0.0), Pair("zmin", 0.0)));
}

TEST(ElectrostaticSolverAccuracy, ThrowsWhenTheSolveIsNotAccurate) {
  // Valid input at the edge of double precision: element matrix entries are about
  // ε₀ εᵣ × edge length ≈ 10⁻¹¹ × 10³⁰⁰ × 10³⁰ m, beyond the largest double (about 1.8 × 10³⁰⁸), so
  // they overflow to infinity and the solve gives NaN. The backward error check must catch it
  // (D-144) instead of returning NaN potentials.
  const TetrahedralMesh mesh = cubePlate(1e30);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(1e300))});

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(
            mesh, materials, STATIC_POINT,
            {{"zmin", FixedPotential{.voltage = 0.0}}, {"zmax", FixedPotential{.voltage = 1.0}}}));
      },
      ThrowsMessage<SolverError>(AllOf(ContainsRegex("backward error -?nan "),
                                       HasSubstr("limit 1e-10"), HasSubstr("9 unknowns"))));
}

TEST(ElectrostaticSolverAccuracy, ThrowsWhenTheMatrixCannotBeFactorised) {
  // Valid input at the other edge of double precision: element matrix entries are about
  // ε₀ εᵣ × edge length ≈ 10⁻¹¹ × 10⁻³⁰⁰ × 10⁻¹⁶ m, below the smallest double (about 4.9 × 10⁻³²⁴),
  // so they underflow to 0. The matrix is then zero, the LDLᵀ factorisation meets a zero pivot,
  // and the solve must fail loudly instead of returning an arbitrary potential.
  const TetrahedralMesh mesh = cubePlate(1e-16);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(1e-300))});

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(
            mesh, materials, STATIC_POINT,
            {{"zmin", FixedPotential{.voltage = 0.0}}, {"zmax", FixedPotential{.voltage = 1.0}}}));
      },
      ThrowsMessage<SolverError>(
          AllOf(HasSubstr("solveElectrostatics: the LDLT factorisation failed"),
                HasSubstr("9 unknowns"))));
}

// Fixed potentials on both plates of a plate mesh.
std::map<std::string, SurfaceCondition> plates() {
  return {{"zmin", FixedPotential{.voltage = 0.0}}, {"zmax", FixedPotential{.voltage = 1.0}}};
}

TEST(ElectrostaticSolverValidation, RejectsANonZeroFrequency) {
  const TetrahedralMesh mesh = cubePlate(0.01);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(
            mesh, materials, OperatingPoint{.frequency = 50.0, .temperature = 293.15}, plates()));
      },
      ThrowsMessage<InvalidArgumentError>(HasSubstr(
          "solveElectrostatics: the operating point's frequency must be 0 Hz, got 50 Hz")));
}

TEST(ElectrostaticSolverValidation, RejectsMaterialsForAMeshWithADifferentNumberOfRegions) {
  const TetrahedralMesh mesh = cubePlate(0.01);
  const TetrahedralMesh other = ets::generateBoxMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.01, .cells = 1}},
      .crossSectionSize = {0.01, 0.01},
      .crossSectionCells = {1, 1},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
  const MaterialAssignment materials(other, {dielectric("slab", Tensor3::isotropic(3.0))});

  EXPECT_THAT(
      [&] { static_cast<void>(ets::solveElectrostatics(mesh, materials, STATIC_POINT, plates())); },
      ThrowsMessage<InvalidArgumentError>(
          HasSubstr("solveElectrostatics: the material assignment was made for a different mesh: "
                    "it has 7 regions, the mesh has 3")));
}

// `mesh` with its regions renamed, in region order, to `names`.
TetrahedralMesh renamedRegions(const TetrahedralMesh &mesh, const std::vector<std::string> &names) {
  std::vector<Region> regions(mesh.regions().begin(), mesh.regions().end());
  for (std::size_t region = 0; region < regions.size(); ++region) {
    regions[region].name = names.at(region);
  }
  return {std::vector<Vector3>(mesh.nodes().begin(), mesh.nodes().end()),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::vector<Triangle>(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end()),
          std::move(regions)};
}

TEST(ElectrostaticSolverValidation, RejectsMaterialsForAMeshWithDifferentRegionNames) {
  const TetrahedralMesh mesh = cubePlate(0.01);
  const TetrahedralMesh other = renamedRegions(mesh, {"core", "zmin", "zmax"});
  const MaterialAssignment materials(other, {dielectric("core", Tensor3::isotropic(3.0))});

  EXPECT_THAT(
      [&] { static_cast<void>(ets::solveElectrostatics(mesh, materials, STATIC_POINT, plates())); },
      ThrowsMessage<InvalidArgumentError>(
          HasSubstr("solveElectrostatics: the material assignment was made for a different mesh: "
                    "its region 0 is \"core\" (volume), the mesh's is \"slab\" (volume)")));
}

// `mesh` with its regions put in the order of `names`, which lists every region name once.
TetrahedralMesh reorderedRegions(const TetrahedralMesh &mesh,
                                 const std::vector<std::string> &names) {
  std::vector<Region> regions;
  std::map<RegionIndex, RegionIndex> newIndex;
  for (const std::string &name : names) {
    const RegionIndex old = mesh.findRegion(name).value();
    newIndex[old] = static_cast<RegionIndex>(regions.size());
    regions.push_back(mesh.regions()[old]);
  }
  std::vector<ets::Tetrahedron> tetrahedra(mesh.tetrahedra().begin(), mesh.tetrahedra().end());
  for (ets::Tetrahedron &tetrahedron : tetrahedra) {
    tetrahedron.region = newIndex.at(tetrahedron.region);
  }
  std::vector<Triangle> triangles(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end());
  for (Triangle &triangle : triangles) {
    triangle.region = newIndex.at(triangle.region);
  }
  return {std::vector<Vector3>(mesh.nodes().begin(), mesh.nodes().end()), std::move(tetrahedra),
          std::move(triangles), std::move(regions)};
}

TEST(ElectrostaticSolverValidation, RejectsMaterialsForAMeshWhoseRegionsDifferInKind) {
  // Both meshes have regions "zmin", "slab", "zmax" in that order, but "zmin" is the volume in
  // one and a surface in the other.
  const TetrahedralMesh mesh = reorderedRegions(cubePlate(0.01), {"zmin", "slab", "zmax"});
  const TetrahedralMesh other = renamedRegions(cubePlate(0.01), {"zmin", "slab", "zmax"});
  const MaterialAssignment materials(other, {dielectric("zmin", Tensor3::isotropic(3.0))});

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(
            mesh, materials, STATIC_POINT,
            {{"zmin", FixedPotential{.voltage = 0.0}}, {"zmax", FixedPotential{.voltage = 1.0}}}));
      },
      ThrowsMessage<InvalidArgumentError>(
          HasSubstr("solveElectrostatics: the material assignment was made for a different mesh: "
                    "its region 0 is \"zmin\" (volume), the mesh's is \"zmin\" (surface)")));
}

// Runs `solve` and returns the ScenarioMismatchError it throws; fails the test if it throws
// nothing or something else.
template <typename Solve> ScenarioMismatchError scenarioMismatchFrom(Solve solve) {
  try {
    solve();
  } catch (const ScenarioMismatchError &error) {
    return error;
  }
  ADD_FAILURE() << "no ScenarioMismatchError was thrown";
  return {{}, ""};
}

TEST(ElectrostaticSolverValidation, ReportsAConditionNamingNoRegionAndTheSurfaceLeftOut) {
  const TetrahedralMesh mesh = cubePlate(0.01);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  const ScenarioMismatchError error = scenarioMismatchFrom([&] {
    static_cast<void>(ets::solveElectrostatics(
        mesh, materials, STATIC_POINT,
        {{"zmin", FixedPotential{.voltage = 0.0}}, {"Zmax", FixedPotential{.voltage = 1.0}}}));
  });

  EXPECT_THAT(error.missingBoundaries(), ElementsAre("Zmax"));
  EXPECT_THAT(error.unusedRegions(), ElementsAre("zmax"));
  EXPECT_THAT(error.missingMaterials(), IsEmpty());
  EXPECT_THAT(error.wrongKind(), IsEmpty());
}

TEST(ElectrostaticSolverValidation, ReportsAConditionNamingAVolumeRegionAsTheWrongKind) {
  const TetrahedralMesh mesh = cubePlate(0.01);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  const ScenarioMismatchError error = scenarioMismatchFrom([&] {
    static_cast<void>(ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                                               {{"zmin", FixedPotential{.voltage = 0.0}},
                                                {"zmax", FixedPotential{.voltage = 1.0}},
                                                {"slab", FixedPotential{.voltage = 2.0}}}));
  });

  EXPECT_THAT(error.wrongKind(), ElementsAre("slab"));
  EXPECT_THAT(error.unusedRegions(), IsEmpty());
  EXPECT_THAT(error.missingBoundaries(), IsEmpty());
  EXPECT_THAT(error.missingMaterials(), IsEmpty());
}

TEST(ElectrostaticSolverValidation, RejectsANonFiniteVoltage) {
  const TetrahedralMesh mesh = cubePlate(0.01);
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(
            mesh, materials, STATIC_POINT,
            {{"zmin", FixedPotential{.voltage = 0.0}},
             {"zmax", FixedPotential{.voltage = std::numeric_limits<double>::infinity()}}}));
      },
      ThrowsMessage<InvalidArgumentError>(HasSubstr(
          "solveElectrostatics: the voltage of surface \"zmax\" must be finite, got inf V")));
}

TEST(ElectrostaticSolverValidation, RejectsANonSymmetricPermittivityNamingItsRegion) {
  // Passive (its symmetric part is positive definite), so Material accepts it (D-120, D-121),
  // but not symmetric, which the electrostatic formulation needs (D-139).
  const TetrahedralMesh mesh = renamedRegions(cubePlate(0.01), {"gel", "zmin", "zmax"});
  const MaterialAssignment materials(
      mesh, {dielectric("gel", Tensor3{{3.0, 0.5, 0.0, 0.0, 3.0, 0.0, 0.0, 0.0, 3.0}})});

  EXPECT_THAT(
      [&] { static_cast<void>(ets::solveElectrostatics(mesh, materials, STATIC_POINT, plates())); },
      ThrowsMessage<InvalidArgumentError>(
          HasSubstr("solveElectrostatics: the relative permittivity of region \"gel\" must be "
                    "symmetric")));
}

TEST(ElectrostaticSolverValidation, RejectsANodeOnTwoSurfacesWithDifferentVoltages) {
  // xmin and zmin share the box's edge along y at x = 0, z = 0.
  const TetrahedralMesh mesh = boxWithFaces(
      BoxMeshSpec{
          .minCorner = {0.0, 0.0, 0.0},
          .layerAxis = ets::Axis::Z,
          .layers = {{.name = "slab", .thickness = 0.01, .cells = 2}},
          .crossSectionSize = {0.01, 0.01},
          .crossSectionCells = {2, 2},
          .transform = std::nullopt,
          .perturbation = std::nullopt,
      },
      {"xmin", "zmin"});
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0))});

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(
            mesh, materials, STATIC_POINT,
            {{"xmin", FixedPotential{.voltage = 0.5}}, {"zmin", FixedPotential{.voltage = 2.0}}}));
      },
      ThrowsMessage<InvalidArgumentError>(
          ContainsRegex("solveElectrostatics: node [0-9]+ at \\(0, [0-9.e-]+, 0\\) m is on "
                        "surfaces \"xmin\" \\(0\\.5 V\\) and \"zmin\" \\(2 V\\), which fix "
                        "different potentials")));
}

// One mesh holding both `first` and `second` as they are (they must not overlap), with the
// regions of `first` before those of `second`.
TetrahedralMesh merged(const TetrahedralMesh &first, const TetrahedralMesh &second) {
  std::vector<Vector3> nodes(first.nodes().begin(), first.nodes().end());
  nodes.insert(nodes.end(), second.nodes().begin(), second.nodes().end());
  std::vector<ets::Tetrahedron> tetrahedra(first.tetrahedra().begin(), first.tetrahedra().end());
  std::vector<Triangle> triangles(first.boundaryTriangles().begin(),
                                  first.boundaryTriangles().end());
  std::vector<Region> regions(first.regions().begin(), first.regions().end());
  regions.insert(regions.end(), second.regions().begin(), second.regions().end());
  const auto nodeOffset = static_cast<ets::NodeIndex>(first.nodes().size());
  const auto regionOffset = static_cast<RegionIndex>(first.regions().size());
  for (ets::Tetrahedron tetrahedron : second.tetrahedra()) {
    for (ets::NodeIndex &node : tetrahedron.nodes) {
      node += nodeOffset;
    }
    tetrahedron.region += regionOffset;
    tetrahedra.push_back(tetrahedron);
  }
  for (Triangle triangle : second.boundaryTriangles()) {
    for (ets::NodeIndex &node : triangle.nodes) {
      node += nodeOffset;
    }
    triangle.region += regionOffset;
    triangles.push_back(triangle);
  }
  return {std::move(nodes), std::move(tetrahedra), std::move(triangles), std::move(regions)};
}

TEST(ElectrostaticSolverValidation, RejectsAConnectedGroupOfRegionsWithNoFixedPotential) {
  // A two-layer block with no surfaces at all, and apart from it a plate between fixed surfaces:
  // nothing fixes the block's potential, which is undetermined up to a constant (D-140). The
  // block comes first in the mesh, so its nodes come before the plate's.
  const TetrahedralMesh block = boxWithFaces(
      BoxMeshSpec{
          .minCorner = {1.0, 0.0, 0.0},
          .layerAxis = ets::Axis::X,
          .layers = {{.name = "inner", .thickness = 0.01, .cells = 1},
                     {.name = "outer", .thickness = 0.01, .cells = 1}},
          .crossSectionSize = {0.01, 0.01},
          .crossSectionCells = {1, 1},
          .transform = std::nullopt,
          .perturbation = std::nullopt,
      },
      {});
  const TetrahedralMesh mesh = merged(block, cubePlate(0.01));
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0)),
                                            dielectric("outer", Tensor3::isotropic(2.0)),
                                            dielectric("inner", Tensor3::isotropic(5.0))});

  EXPECT_THAT(
      [&] { static_cast<void>(ets::solveElectrostatics(mesh, materials, STATIC_POINT, plates())); },
      ThrowsMessage<InvalidArgumentError>(HasSubstr(
          "solveElectrostatics: the connected group of volume regions \"inner\", \"outer\" "
          "touches no fixed-potential surface, so its potential is undetermined (D-140)")));
}

TEST(ElectrostaticSolverValidation, RejectsAGroupWhoseOnlySurfacesAreNatural) {
  // A two-layer block whose six faces are all Natural, and apart from it a plate between fixed
  // surfaces: a Natural surface fixes nothing, so the block's potential is undetermined (D-140).
  const TetrahedralMesh block =
      renamedRegions(ets::generateBoxMesh(BoxMeshSpec{
                         .minCorner = {1.0, 0.0, 0.0},
                         .layerAxis = ets::Axis::X,
                         .layers = {{.name = "inner", .thickness = 0.01, .cells = 1},
                                    {.name = "outer", .thickness = 0.01, .cells = 1}},
                         .crossSectionSize = {0.01, 0.01},
                         .crossSectionCells = {1, 1},
                         .transform = std::nullopt,
                         .perturbation = std::nullopt,
                     }),
                     {"inner", "outer", "left", "right", "front", "back", "bottom", "top"});
  const TetrahedralMesh mesh = merged(block, cubePlate(0.01));
  const MaterialAssignment materials(mesh, {dielectric("slab", Tensor3::isotropic(3.0)),
                                            dielectric("outer", Tensor3::isotropic(2.0)),
                                            dielectric("inner", Tensor3::isotropic(5.0))});
  std::map<std::string, SurfaceCondition> conditions = plates();
  for (const char *face : {"left", "right", "front", "back", "bottom", "top"}) {
    conditions.emplace(face, Natural{});
  }

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::solveElectrostatics(mesh, materials, STATIC_POINT, conditions));
      },
      ThrowsMessage<InvalidArgumentError>(HasSubstr(
          "solveElectrostatics: the connected group of volume regions \"inner\", \"outer\" "
          "touches no fixed-potential surface, so its potential is undetermined (D-140)")));
}

} // namespace
