// The validation benchmarks' error measures (D-160), checked on the unit cube, where every
// integral of a polynomial of degree at most 5 has a closed form.

#include "BenchmarkErrors.hpp"

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using ets::BoxMeshSpec;
using ets::TetrahedralMesh;
using ets::Tetrahedron;
using ets::Vector3;
using ets::test::fieldL2Error;
using ets::test::l2Norm;
using ets::test::maxNodalError;
using ets::test::meanElementSize;
using ets::test::observedOrder;
using ets::test::potentialL2Error;

// The degree-5 rule integrates every polynomial of degree at most 5 exactly, so only rounding
// separates these results from the closed forms: a few hundred terms of size 1e-2, each
// rounded to 1e-16. Measured: at most 2.2e-16 relative and 3.1e-16 absolute.
constexpr double EXACT_RELATIVE_TOLERANCE = 1e-14;
constexpr double EXACT_ABSOLUTE_TOLERANCE = 1e-15;

// The unit cube [0, 1]³ in 3 × 3 × 3 cells, with its interior nodes moved by up to 0.2 of a cell
// (seed 11), so the tetrahedra are irregular but still fill the cube exactly (D-82).
TetrahedralMesh unitCube() {
  return ets::generateBoxMesh(
      BoxMeshSpec{.minCorner = {0.0, 0.0, 0.0},
                  .layerAxis = ets::Axis::Z,
                  .layers = {{.name = "cube", .thickness = 1.0, .cells = 3}},
                  .crossSectionSize = {1.0, 1.0},
                  .crossSectionCells = {3, 3},
                  .transform = {},
                  .perturbation = {{.fraction = 0.2, .seed = 11}}});
}

// The unit cube in two layers along z, "lower" (z < 0.5) and "upper" (z > 0.5), 2 × 2 cells
// across and 1 cell through each layer.
TetrahedralMesh twoLayerCube() {
  return ets::generateBoxMesh(
      BoxMeshSpec{.minCorner = {0.0, 0.0, 0.0},
                  .layerAxis = ets::Axis::Z,
                  .layers = {{.name = "lower", .thickness = 0.5, .cells = 1},
                             {.name = "upper", .thickness = 0.5, .cells = 1}},
                  .crossSectionSize = {1.0, 1.0},
                  .crossSectionCells = {2, 2},
                  .transform = {},
                  .perturbation = {}});
}

std::vector<double> nodalValuesOf(const TetrahedralMesh &mesh,
                                  double (*function)(const Vector3 &)) {
  std::vector<double> values;
  for (const Vector3 &node : mesh.nodes()) {
    values.push_back(function(node));
  }
  return values;
}

double xOf(const Vector3 &point) { return point.x; }
double linear(const Vector3 &point) { return (2.0 * point.x) - point.y + (3.0 * point.z) + 1.0; }

// √(∫ x⁴ dV) over the unit cube = √(1/5).
constexpr double ROOT_ONE_FIFTH = 0.4472135954999579;
// √(∫ (x² + 2² + z²) dV) over the unit cube = √(1/3 + 4 + 1/3) = √(14/3).
constexpr double ROOT_FOURTEEN_THIRDS = 2.160246899469287;

TEST(MeanElementSize, IsTheCubeRootOfTheMeanTetrahedronVolume) {
  // 3 × 3 × 3 cells of 6 tetrahedra fill a volume of 1: h = (1/162)^(1/3).
  constexpr double EXPECTED_SIZE = 0.18344040271636816;

  EXPECT_NEAR(meanElementSize(unitCube()), EXPECTED_SIZE, EXACT_RELATIVE_TOLERANCE * EXPECTED_SIZE);
}

TEST(ObservedOrder, IsTheLogarithmOfTheErrorRatioOverTheSizeRatio) {
  // ln(4) / ln(2) = 2.
  EXPECT_NEAR(observedOrder(4e-3, 1e-3, 0.2, 0.1), 2.0, EXACT_ABSOLUTE_TOLERANCE);
  // ln(27) / ln(3) = 3.
  EXPECT_NEAR(observedOrder(0.27, 0.01, 0.3, 0.1), 3.0, EXACT_ABSOLUTE_TOLERANCE);
}

struct RejectedOrderCase {
  const char *name;
  double coarseError;
  double fineError;
  double coarseSize;
  double fineSize;
};

class ObservedOrderRejects : public ::testing::TestWithParam<RejectedOrderCase> {};

TEST_P(ObservedOrderRejects, InputsWithNoOrder) {
  const RejectedOrderCase &input = GetParam();

  EXPECT_THROW(static_cast<void>(observedOrder(input.coarseError, input.fineError, input.coarseSize,
                                               input.fineSize)),
               std::invalid_argument);
}

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INFINITE = std::numeric_limits<double>::infinity();

INSTANTIATE_TEST_SUITE_P(
    Cases, ObservedOrderRejects,
    ::testing::Values(RejectedOrderCase{"ZeroCoarseError", 0.0, 1e-3, 0.2, 0.1},
                      RejectedOrderCase{"NegativeFineError", 4e-3, -1e-3, 0.2, 0.1},
                      RejectedOrderCase{"NaNCoarseError", NOT_A_NUMBER, 1e-3, 0.2, 0.1},
                      RejectedOrderCase{"InfiniteFineError", 4e-3, INFINITE, 0.2, 0.1},
                      RejectedOrderCase{"ZeroCoarseSize", 4e-3, 1e-3, 0.0, 0.1},
                      RejectedOrderCase{"NegativeFineSize", 4e-3, 1e-3, 0.2, -0.1},
                      RejectedOrderCase{"InfiniteCoarseSize", 4e-3, 1e-3, INFINITE, 0.1},
                      RejectedOrderCase{"NaNFineSize", 4e-3, 1e-3, 0.2, NOT_A_NUMBER},
                      RejectedOrderCase{"EqualSizes", 4e-3, 1e-3, 0.1, 0.1}),
    [](const ::testing::TestParamInfo<RejectedOrderCase> &testCase) {
      return std::string(testCase.param.name);
    });

TEST(L2Norm, IntegratesTheSquareOfAScalarFunction) {
  EXPECT_NEAR(l2Norm(unitCube(), [](const Vector3 &point) { return point.x * point.x; }),
              ROOT_ONE_FIFTH, EXACT_RELATIVE_TOLERANCE * ROOT_ONE_FIFTH);
}

TEST(L2Norm, IntegratesTheSquaredLengthOfAVectorFunction) {
  EXPECT_NEAR(
      l2Norm(unitCube(), [](const Vector3 &point) { return Vector3{point.x, 2.0, point.z}; }),
      ROOT_FOURTEEN_THIRDS, EXACT_RELATIVE_TOLERANCE * ROOT_FOURTEEN_THIRDS);
}

TEST(PotentialL2Error, MeasuresTheDifferenceFromTheExactPotential) {
  const TetrahedralMesh mesh = unitCube();
  const std::vector<double> zero(mesh.nodes().size(), 0.0);

  // φ_h = 0 against φ = x²: the error is √(∫ x⁴ dV).
  EXPECT_NEAR(potentialL2Error(mesh, zero, [](const Vector3 &point) { return point.x * point.x; }),
              ROOT_ONE_FIFTH, EXACT_RELATIVE_TOLERANCE * ROOT_ONE_FIFTH);
}

TEST(PotentialL2Error, InterpolatesTheNodalValuesLinearlyInEachTetrahedron) {
  const TetrahedralMesh mesh = unitCube();

  // φ_h interpolates x exactly, so against φ = x + x² the error is again √(∫ x⁴ dV).
  EXPECT_NEAR(potentialL2Error(mesh, nodalValuesOf(mesh, xOf),
                               [](const Vector3 &point) { return point.x + (point.x * point.x); }),
              ROOT_ONE_FIFTH, EXACT_RELATIVE_TOLERANCE * ROOT_ONE_FIFTH);
}

TEST(PotentialL2Error, IsZeroWhenTheNodalValuesInterpolateALinearPotential) {
  const TetrahedralMesh mesh = unitCube();

  EXPECT_NEAR(potentialL2Error(mesh, nodalValuesOf(mesh, linear), linear), 0.0,
              EXACT_ABSOLUTE_TOLERANCE);
}

TEST(FieldL2Error, MeasuresTheDifferenceFromTheExactField) {
  const TetrahedralMesh mesh = unitCube();
  const std::vector<Vector3> uniform(mesh.tetrahedra().size(), Vector3{1.0, 0.0, 0.0});

  // E_h = (1, 0, 0) against E = (1 + x, 2, z): the difference is (−x, −2, −z).
  EXPECT_NEAR(
      fieldL2Error(mesh, uniform,
                   [](const Vector3 &point) { return Vector3{1.0 + point.x, 2.0, point.z}; }),
      ROOT_FOURTEEN_THIRDS, EXACT_RELATIVE_TOLERANCE * ROOT_FOURTEEN_THIRDS);
}

TEST(FieldL2Error, TakesEachTetrahedronsOwnValue) {
  const TetrahedralMesh mesh = twoLayerCube();
  std::vector<Vector3> values;
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    values.push_back(mesh.regions()[tetrahedron.region].name == "upper" ? Vector3{3.0, 2.0, -1.0}
                                                                        : Vector3{1.0, 0.0, 0.0});
  }

  // Against E = (1, 0, 0) only the upper half, of volume 1/2, is off, by (2, 2, −1), of squared
  // length 9: the error is √(9 · 1/2) = 3 / √2. Every component differs between the layers, so
  // taking any component from the wrong tetrahedron changes the result.
  constexpr double EXPECTED_ERROR = 3.0 / std::numbers::sqrt2;
  EXPECT_NEAR(fieldL2Error(mesh, values, [](const Vector3 &) { return Vector3{1.0, 0.0, 0.0}; }),
              EXPECTED_ERROR, EXACT_RELATIVE_TOLERANCE * EXPECTED_ERROR);
}

TEST(MaxNodalError, IsTheLargestDifferenceAtAnyNode) {
  const TetrahedralMesh mesh = unitCube();
  std::vector<double> values = nodalValuesOf(mesh, xOf);
  constexpr std::size_t RAISED_NODE = 5;
  constexpr std::size_t LOWERED_NODE = 9;
  values[RAISED_NODE] += 0.3;
  values[LOWERED_NODE] -= 0.5;

  EXPECT_NEAR(maxNodalError(mesh, values, xOf), 0.5, EXACT_ABSOLUTE_TOLERANCE);
}

TEST(BenchmarkErrors, RejectNodalValuesThatAreNotOnePerNode) {
  const TetrahedralMesh mesh = unitCube();
  const std::vector<double> tooFew(mesh.nodes().size() - 1, 0.0);

  EXPECT_THROW(static_cast<void>(potentialL2Error(mesh, tooFew, xOf)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(maxNodalError(mesh, tooFew, xOf)), std::invalid_argument);
}

TEST(BenchmarkErrors, RejectElementValuesThatAreNotOnePerTetrahedron) {
  const TetrahedralMesh mesh = unitCube();
  const std::vector<Vector3> tooMany(mesh.tetrahedra().size() + 1, Vector3{0.0, 0.0, 0.0});

  EXPECT_THROW(static_cast<void>(fieldL2Error(
                   mesh, tooMany, [](const Vector3 &) { return Vector3{0.0, 0.0, 0.0}; })),
               std::invalid_argument);
}

} // namespace
