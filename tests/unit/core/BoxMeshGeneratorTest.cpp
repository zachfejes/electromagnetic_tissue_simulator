#include "ets/core/BoxMeshGenerator.hpp"

#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <vector>

namespace {

using ::testing::DoubleNear;
using ::testing::Each;
using ::testing::ElementsAre;
using ::testing::FieldsAre;
using ::testing::UnorderedElementsAre;

// Coordinates are built as min + i * spacing, so they are exact to rounding.
constexpr double POSITION_TOLERANCE = 1e-12;
// Sums of a few dozen volumes or areas: rounding only.
constexpr double SUM_RELATIVE_TOLERANCE = 1e-12;

// A single copper layer 0.4 m thick in 2 cells along z, on a 0.3 m x 0.2 m
// cross-section of 1 x 1 cells, starting at (1, 2, 3) m.
ets::BoxMeshSpec validSpec() {
  return ets::BoxMeshSpec{
      .minCorner = {1.0, 2.0, 3.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "copper", .thickness = 0.4, .cells = 2}},
      .crossSectionSize = {0.3, 0.2},
      .crossSectionCells = {1, 1},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  };
}

// Test oracle, independent of the generator: the signed volume of a tetrahedron.
double tetrahedronVolume(const ets::TetrahedralMesh &mesh, const ets::Tetrahedron &tetrahedron) {
  const ets::Vector3 &a = mesh.nodes()[tetrahedron.nodes[0]];
  const ets::Vector3 &b = mesh.nodes()[tetrahedron.nodes[1]];
  const ets::Vector3 &c = mesh.nodes()[tetrahedron.nodes[2]];
  const ets::Vector3 &d = mesh.nodes()[tetrahedron.nodes[3]];
  const double ux = b.x - a.x;
  const double uy = b.y - a.y;
  const double uz = b.z - a.z;
  const double vx = c.x - a.x;
  const double vy = c.y - a.y;
  const double vz = c.z - a.z;
  const double wx = d.x - a.x;
  const double wy = d.y - a.y;
  const double wz = d.z - a.z;
  return ((ux * ((vy * wz) - (vz * wy))) - (uy * ((vx * wz) - (vz * wx))) +
          (uz * ((vx * wy) - (vy * wx)))) /
         6.0;
}

// Test oracle: the area of a triangle, half the length of the edge cross product.
double triangleArea(const ets::TetrahedralMesh &mesh, const ets::Triangle &triangle) {
  const ets::Vector3 &a = mesh.nodes()[triangle.nodes[0]];
  const ets::Vector3 &b = mesh.nodes()[triangle.nodes[1]];
  const ets::Vector3 &c = mesh.nodes()[triangle.nodes[2]];
  const double ux = b.x - a.x;
  const double uy = b.y - a.y;
  const double uz = b.z - a.z;
  const double vx = c.x - a.x;
  const double vy = c.y - a.y;
  const double vz = c.z - a.z;
  const double cx = (uy * vz) - (uz * vy);
  const double cy = (uz * vx) - (ux * vz);
  const double cz = (ux * vy) - (uy * vx);
  return 0.5 * std::sqrt((cx * cx) + (cy * cy) + (cz * cz));
}

double coordinate(const ets::Vector3 &point, ets::Axis axis) {
  switch (axis) {
  case ets::Axis::X:
    return point.x;
  case ets::Axis::Y:
    return point.y;
  case ets::Axis::Z:
    return point.z;
  }
  return 0.0;
}

TEST(BoxMeshGeneratorSingleLayer, CreatesTheGridNodes) {
  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(validSpec());

  const auto at = [](double x, double y, double z) {
    return FieldsAre(DoubleNear(x, POSITION_TOLERANCE), DoubleNear(y, POSITION_TOLERANCE),
                     DoubleNear(z, POSITION_TOLERANCE));
  };
  EXPECT_THAT(mesh.nodes(),
              UnorderedElementsAre(at(1.0, 2.0, 3.0), at(1.3, 2.0, 3.0), at(1.0, 2.2, 3.0),
                                   at(1.3, 2.2, 3.0), at(1.0, 2.0, 3.2), at(1.3, 2.0, 3.2),
                                   at(1.0, 2.2, 3.2), at(1.3, 2.2, 3.2), at(1.0, 2.0, 3.4),
                                   at(1.3, 2.0, 3.4), at(1.0, 2.2, 3.4), at(1.3, 2.2, 3.4)));
}

TEST(BoxMeshGeneratorSingleLayer, CreatesSixTetrahedraPerCellInTheLayerRegion) {
  constexpr std::size_t EXPECTED_TETRAHEDRON_COUNT = 12;
  constexpr ets::RegionIndex EXPECTED_REGION = 0;

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(validSpec());

  EXPECT_EQ(mesh.tetrahedra().size(), EXPECTED_TETRAHEDRON_COUNT);
  EXPECT_THAT(mesh.tetrahedra(),
              Each(::testing::Field(&ets::Tetrahedron::region, EXPECTED_REGION)));
}

TEST(BoxMeshGeneratorSingleLayer, NamesTheLayerThenTheSixFaces) {
  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(validSpec());

  EXPECT_THAT(mesh.regions(),
              ElementsAre(FieldsAre("copper", ets::RegionKind::Volume, std::nullopt),
                          FieldsAre("xmin", ets::RegionKind::Surface, std::nullopt),
                          FieldsAre("xmax", ets::RegionKind::Surface, std::nullopt),
                          FieldsAre("ymin", ets::RegionKind::Surface, std::nullopt),
                          FieldsAre("ymax", ets::RegionKind::Surface, std::nullopt),
                          FieldsAre("zmin", ets::RegionKind::Surface, std::nullopt),
                          FieldsAre("zmax", ets::RegionKind::Surface, std::nullopt)));
}

TEST(BoxMeshGeneratorSingleLayer, TetrahedraFillTheBoxVolume) {
  constexpr double EXPECTED_VOLUME = 0.024; // 0.3 m x 0.2 m x 0.4 m

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(validSpec());

  double totalVolume = 0.0;
  for (const ets::Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    totalVolume += tetrahedronVolume(mesh, tetrahedron);
  }
  EXPECT_NEAR(totalVolume, EXPECTED_VOLUME, EXPECTED_VOLUME * SUM_RELATIVE_TOLERANCE);
}

struct FaceCase {
  std::string name;
  ets::Axis normalAxis;
  double planeCoordinate;
  std::size_t triangleCount;
  double area;
};

class BoxMeshGeneratorFaces : public ::testing::TestWithParam<FaceCase> {};

TEST_P(BoxMeshGeneratorFaces, CoversTheFaceWithTrianglesOnItsPlane) {
  const FaceCase &face = GetParam();

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(validSpec());

  const std::optional<ets::RegionIndex> region = mesh.findRegion(face.name);
  ASSERT_TRUE(region.has_value());
  // value_or is safe here: the assertion above has already returned if empty.
  const ets::RegionIndex faceRegion = region.value_or(0);
  std::size_t triangleCount = 0;
  double totalArea = 0.0;
  for (const ets::Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region != faceRegion) {
      continue;
    }
    ++triangleCount;
    totalArea += triangleArea(mesh, triangle);
    for (const ets::NodeIndex node : triangle.nodes) {
      EXPECT_NEAR(coordinate(mesh.nodes()[node], face.normalAxis), face.planeCoordinate,
                  POSITION_TOLERANCE);
    }
  }
  EXPECT_EQ(triangleCount, face.triangleCount);
  EXPECT_NEAR(totalArea, face.area, face.area * SUM_RELATIVE_TOLERANCE);
}

// Faces normal to x and y span 1 x 2 cells; faces normal to z span 1 x 1 cells.
INSTANTIATE_TEST_SUITE_P(BoxMeshGenerator, BoxMeshGeneratorFaces,
                         ::testing::Values(FaceCase{"xmin", ets::Axis::X, 1.0, 4, 0.08},
                                           FaceCase{"xmax", ets::Axis::X, 1.3, 4, 0.08},
                                           FaceCase{"ymin", ets::Axis::Y, 2.0, 4, 0.12},
                                           FaceCase{"ymax", ets::Axis::Y, 2.2, 4, 0.12},
                                           FaceCase{"zmin", ets::Axis::Z, 3.0, 2, 0.06},
                                           FaceCase{"zmax", ets::Axis::Z, 3.4, 2, 0.06}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

// Two layers, 0.1 m copper in 2 cells and 0.6 m air in 3 cells, on a
// 0.2 m x 0.3 m cross-section of 1 x 2 cells, starting at (1, 2, 3) m.
struct LayeredCase {
  std::string name;
  ets::Axis axis;
  double layerStart;                              // minCorner along the layer axis
  ets::Vector3 expectedMax;                       // the box's maximum corner
  std::array<std::size_t, 3> expectedPlaneCounts; // distinct x, y, z node coordinates
};

class BoxMeshGeneratorLayers : public ::testing::TestWithParam<LayeredCase> {
protected:
  static ets::BoxMeshSpec layeredSpec(ets::Axis axis) {
    return ets::BoxMeshSpec{
        .minCorner = {1.0, 2.0, 3.0},
        .layerAxis = axis,
        .layers = {{.name = "copper", .thickness = 0.1, .cells = 2},
                   {.name = "air", .thickness = 0.6, .cells = 3}},
        .crossSectionSize = {0.2, 0.3},
        .crossSectionCells = {1, 2},
        .transform = std::nullopt,
        .perturbation = std::nullopt,
    };
  }
};

TEST_P(BoxMeshGeneratorLayers, SpansTheLayersAndCrossSection) {
  const LayeredCase &layered = GetParam();
  const ets::Vector3 expectedMin{1.0, 2.0, 3.0};

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(layeredSpec(layered.axis));

  for (const ets::Axis axis : {ets::Axis::X, ets::Axis::Y, ets::Axis::Z}) {
    const auto [lowest, highest] =
        std::ranges::minmax(mesh.nodes() | std::views::transform([axis](const ets::Vector3 &node) {
                              return coordinate(node, axis);
                            }));
    EXPECT_NEAR(lowest, coordinate(expectedMin, axis), POSITION_TOLERANCE);
    EXPECT_NEAR(highest, coordinate(layered.expectedMax, axis), POSITION_TOLERANCE);
  }
}

TEST_P(BoxMeshGeneratorLayers, PlacesGridPlanesWithEachLayersOwnSpacing) {
  const LayeredCase &layered = GetParam();
  // Copper planes every 0.05 m, then air planes every 0.2 m.
  const std::vector<double> expectedOffsets{0.0, 0.05, 0.1, 0.3, 0.5, 0.7};

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(layeredSpec(layered.axis));

  std::set<double> planes;
  for (const ets::Vector3 &node : mesh.nodes()) {
    planes.insert(coordinate(node, layered.axis) - layered.layerStart);
  }
  ASSERT_EQ(planes.size(), expectedOffsets.size());
  EXPECT_THAT(std::vector<double>(planes.begin(), planes.end()),
              ::testing::Pointwise(DoubleNear(POSITION_TOLERANCE), expectedOffsets));
}

TEST_P(BoxMeshGeneratorLayers, PutsEachTetrahedronInTheLayerContainingIt) {
  const LayeredCase &layered = GetParam();
  constexpr ets::RegionIndex COPPER = 0;
  constexpr ets::RegionIndex AIR = 1;
  constexpr std::size_t EXPECTED_COPPER_TETRAHEDRA = 24; // 6 x (2 x 1 x 2) cells
  constexpr std::size_t EXPECTED_AIR_TETRAHEDRA = 36;    // 6 x (3 x 1 x 2) cells
  constexpr double COPPER_TOP_OFFSET = 0.1;

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(layeredSpec(layered.axis));

  EXPECT_THAT(mesh.regions()[COPPER], FieldsAre("copper", ets::RegionKind::Volume, std::nullopt));
  EXPECT_THAT(mesh.regions()[AIR], FieldsAre("air", ets::RegionKind::Volume, std::nullopt));
  std::size_t copperCount = 0;
  std::size_t airCount = 0;
  for (const ets::Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    double centroidOffset = 0.0;
    for (const ets::NodeIndex node : tetrahedron.nodes) {
      centroidOffset += (coordinate(mesh.nodes()[node], layered.axis) - layered.layerStart) / 4.0;
    }
    if (tetrahedron.region == COPPER) {
      ++copperCount;
      EXPECT_LT(centroidOffset, COPPER_TOP_OFFSET);
    } else {
      ++airCount;
      EXPECT_EQ(tetrahedron.region, AIR);
      EXPECT_GT(centroidOffset, COPPER_TOP_OFFSET);
    }
  }
  EXPECT_EQ(copperCount, EXPECTED_COPPER_TETRAHEDRA);
  EXPECT_EQ(airCount, EXPECTED_AIR_TETRAHEDRA);
}

TEST_P(BoxMeshGeneratorLayers, SplitsEachAxisIntoItsCells) {
  const LayeredCase &layered = GetParam();

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(layeredSpec(layered.axis));

  const std::array<ets::Axis, 3> axes{ets::Axis::X, ets::Axis::Y, ets::Axis::Z};
  for (std::size_t axis = 0; axis < axes.size(); ++axis) {
    std::set<double> planes;
    for (const ets::Vector3 &node : mesh.nodes()) {
      planes.insert(coordinate(node, axes.at(axis)));
    }
    EXPECT_EQ(planes.size(), layered.expectedPlaneCounts.at(axis));
  }
}

// The cross-section sizes (0.2, 0.3) and cells (1, 2) apply to the other two
// axes in x, y, z order; the layer axis has 2 + 3 cells, so 6 planes.
INSTANTIATE_TEST_SUITE_P(
    BoxMeshGenerator, BoxMeshGeneratorLayers,
    ::testing::Values(LayeredCase{"AlongX", ets::Axis::X, 1.0, {1.7, 2.2, 3.3}, {6, 2, 3}},
                      LayeredCase{"AlongY", ets::Axis::Y, 2.0, {1.2, 2.7, 3.3}, {2, 6, 3}},
                      LayeredCase{"AlongZ", ets::Axis::Z, 3.0, {1.2, 2.3, 3.7}, {2, 3, 6}}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

struct InvalidSpecCase {
  std::string name;
  std::function<void(ets::BoxMeshSpec &)> breakSpec;
  std::string expectedField;
};

class BoxMeshGeneratorRejectedSpec : public ::testing::TestWithParam<InvalidSpecCase> {};

TEST_P(BoxMeshGeneratorRejectedSpec, ThrowsInvalidArgumentErrorNamingTheField) {
  const InvalidSpecCase &invalid = GetParam();
  ets::BoxMeshSpec spec = validSpec();
  invalid.breakSpec(spec);

  EXPECT_THAT([&spec] { static_cast<void>(ets::generateBoxMesh(spec)); },
              ::testing::Throws<ets::InvalidArgumentError>(::testing::Property(
                  &ets::InvalidArgumentError::what, ::testing::HasSubstr(invalid.expectedField))));
}

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
// A deliberately out-of-range value, to test that it's rejected.
// NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
constexpr auto OUT_OF_RANGE_AXIS = static_cast<ets::Axis>(3);
constexpr double INFINITE = std::numeric_limits<double>::infinity();

INSTANTIATE_TEST_SUITE_P(BoxMeshGenerator, BoxMeshGeneratorRejectedSpec,
                         ::testing::Values(InvalidSpecCase{"NoLayers",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers.clear();
                                                           },
                                                           "layers"},
                                           InvalidSpecCase{"EmptyLayerName",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].name = "";
                                                           },
                                                           "layers[0].name"},
                                           InvalidSpecCase{"DuplicateLayerName",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers.push_back(
                                                                 {.name = "copper",
                                                                  .thickness = 0.1,
                                                                  .cells = 1});
                                                           },
                                                           "layers[1].name"},
                                           InvalidSpecCase{"LayerNamedLikeAFace",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].name = "zmin";
                                                           },
                                                           "layers[0].name"},
                                           InvalidSpecCase{"LayerNameWithAControlCharacter",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].name = "cop\tper";
                                                           },
                                                           "layers[0].name"},
                                           InvalidSpecCase{"LayerNameNotValidUtf8",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].name = "copp\xFF";
                                                           },
                                                           "layers[0].name"},
                                           InvalidSpecCase{"ZeroThickness",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].thickness = 0.0;
                                                           },
                                                           "layers[0].thickness"},
                                           InvalidSpecCase{"NegativeThickness",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].thickness = -0.1;
                                                           },
                                                           "layers[0].thickness"},
                                           InvalidSpecCase{"NotANumberThickness",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].thickness =
                                                                 NOT_A_NUMBER;
                                                           },
                                                           "layers[0].thickness"},
                                           InvalidSpecCase{"InfiniteThickness",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].thickness = INFINITE;
                                                           },
                                                           "layers[0].thickness"},
                                           InvalidSpecCase{"ZeroLayerCells",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layers[0].cells = 0;
                                                           },
                                                           "layers[0].cells"},
                                           InvalidSpecCase{"ZeroCrossSectionSize",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.crossSectionSize[1] = 0.0;
                                                           },
                                                           "crossSectionSize[1]"},
                                           InvalidSpecCase{"NotANumberCrossSectionSize",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.crossSectionSize[0] =
                                                                 NOT_A_NUMBER;
                                                           },
                                                           "crossSectionSize[0]"},
                                           InvalidSpecCase{"ZeroCrossSectionCells",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.crossSectionCells[0] = 0;
                                                           },
                                                           "crossSectionCells[0]"},
                                           InvalidSpecCase{"NotANumberMinCornerX",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.minCorner.x = NOT_A_NUMBER;
                                                           },
                                                           "minCorner"},
                                           InvalidSpecCase{"InfiniteMinCornerZ",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.minCorner.z = INFINITE;
                                                           },
                                                           "minCorner"},
                                           InvalidSpecCase{"InfiniteMinCorner",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.minCorner.y = -INFINITE;
                                                           },
                                                           "minCorner"},
                                           InvalidSpecCase{"ZeroRotationAxis",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.transform = ets::BoxTransform{
                                                                 .rotationAxis = {0.0, 0.0, 0.0},
                                                                 .rotationAngle = 1.0,
                                                                 .translation = {0.0, 0.0, 0.0}};
                                                           },
                                                           "transform.rotationAxis"},
                                           InvalidSpecCase{
                                               "NotANumberRotationAxis",
                                               [](ets::BoxMeshSpec &spec) {
                                                 spec.transform = ets::BoxTransform{
                                                     .rotationAxis = {0.0, NOT_A_NUMBER, 1.0},
                                                     .rotationAngle = 1.0,
                                                     .translation = {0.0, 0.0, 0.0}};
                                               },
                                               "transform.rotationAxis"},
                                           InvalidSpecCase{"InfiniteRotationAngle",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.transform = ets::BoxTransform{
                                                                 .rotationAxis = {0.0, 0.0, 1.0},
                                                                 .rotationAngle = INFINITE,
                                                                 .translation = {0.0, 0.0, 0.0}};
                                                           },
                                                           "transform.rotationAngle"},
                                           InvalidSpecCase{"NotANumberTranslation",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.transform = ets::BoxTransform{
                                                                 .rotationAxis = {0.0, 0.0, 1.0},
                                                                 .rotationAngle = 1.0,
                                                                 .translation = {0.0, 0.0,
                                                                                 NOT_A_NUMBER}};
                                                           },
                                                           "transform.translation"},
                                           InvalidSpecCase{"NegativePerturbationFraction",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.perturbation =
                                                                 ets::BoxPerturbation{
                                                                     .fraction = -0.1, .seed = 1};
                                                           },
                                                           "perturbation.fraction"},
                                           InvalidSpecCase{"PerturbationFractionAboveTheLimit",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.perturbation =
                                                                 ets::BoxPerturbation{
                                                                     .fraction = 0.25, .seed = 1};
                                                           },
                                                           "perturbation.fraction"},
                                           InvalidSpecCase{"NotANumberPerturbationFraction",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.perturbation =
                                                                 ets::BoxPerturbation{
                                                                     .fraction = NOT_A_NUMBER,
                                                                     .seed = 1};
                                                           },
                                                           "perturbation.fraction"},
                                           InvalidSpecCase{"LayerAxisOutOfRange",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.layerAxis = OUT_OF_RANGE_AXIS;
                                                           },
                                                           "layerAxis"},
                                           // 2001 x 2001 x 1101 nodes is more than a 32-bit node
                                           // index can address.
                                           InvalidSpecCase{"TooManyNodes",
                                                           [](ets::BoxMeshSpec &spec) {
                                                             spec.crossSectionCells = {2000, 2000};
                                                             spec.layers[0].cells = 1100;
                                                           },
                                                           "too many nodes"}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

// The valid spec spans x in [1.0, 1.3], y in [2.0, 2.2], z in [3.0, 3.4] m.
ets::BoxMeshSpec transformedSpec(ets::Vector3 axis, double angle, ets::Vector3 translation) {
  ets::BoxMeshSpec spec = validSpec();
  spec.transform =
      ets::BoxTransform{.rotationAxis = axis, .rotationAngle = angle, .translation = translation};
  return spec;
}

constexpr double QUARTER_TURN = std::numbers::pi / 2.0;

struct Bounds {
  ets::Vector3 min;
  ets::Vector3 max;
};

void expectBounds(const ets::TetrahedralMesh &mesh, const Bounds &expected) {
  for (const ets::Axis axis : {ets::Axis::X, ets::Axis::Y, ets::Axis::Z}) {
    const auto [lowest, highest] =
        std::ranges::minmax(mesh.nodes() | std::views::transform([axis](const ets::Vector3 &node) {
                              return coordinate(node, axis);
                            }));
    EXPECT_NEAR(lowest, coordinate(expected.min, axis), POSITION_TOLERANCE);
    EXPECT_NEAR(highest, coordinate(expected.max, axis), POSITION_TOLERANCE);
  }
}

TEST(BoxMeshGeneratorTransform, TranslatesEveryNode) {
  const ets::TetrahedralMesh mesh =
      ets::generateBoxMesh(transformedSpec({0.0, 0.0, 1.0}, 0.0, {10.0, -20.0, 0.5}));

  expectBounds(mesh, {.min = {11.0, -18.0, 3.5}, .max = {11.3, -17.8, 3.9}});
}

TEST(BoxMeshGeneratorTransform, RotatesAQuarterTurnAboutZ) {
  // (x, y, z) -> (-y, x, z)
  const ets::TetrahedralMesh mesh =
      ets::generateBoxMesh(transformedSpec({0.0, 0.0, 1.0}, QUARTER_TURN, {0.0, 0.0, 0.0}));

  expectBounds(mesh, {.min = {-2.2, 1.0, 3.0}, .max = {-2.0, 1.3, 3.4}});
}

TEST(BoxMeshGeneratorTransform, RotatesAQuarterTurnAboutY) {
  // (x, y, z) -> (z, y, -x)
  const ets::TetrahedralMesh mesh =
      ets::generateBoxMesh(transformedSpec({0.0, 1.0, 0.0}, QUARTER_TURN, {0.0, 0.0, 0.0}));

  expectBounds(mesh, {.min = {3.0, 2.0, -1.3}, .max = {3.4, 2.2, -1.0}});
}

TEST(BoxMeshGeneratorTransform, RotatesBeforeTranslating) {
  // Rotate first: (1, 2, 3) -> (-2, 1, 3), then translate by (10, 0, 0).
  const ets::TetrahedralMesh mesh =
      ets::generateBoxMesh(transformedSpec({0.0, 0.0, 1.0}, QUARTER_TURN, {10.0, 0.0, 0.0}));

  expectBounds(mesh, {.min = {7.8, 1.0, 3.0}, .max = {8.0, 1.3, 3.4}});
}

TEST(BoxMeshGeneratorTransform, RotatesAboutAnUnnormalisedDiagonalAxis) {
  // A third of a turn about (1, 1, 1) cycles the axes: (x, y, z) -> (z, x, y).
  // The axis is given with length 2 * sqrt(3) to check it is normalised.
  constexpr double THIRD_TURN = 2.0 * std::numbers::pi / 3.0;
  const ets::TetrahedralMesh mesh =
      ets::generateBoxMesh(transformedSpec({2.0, 2.0, 2.0}, THIRD_TURN, {0.0, 0.0, 0.0}));

  expectBounds(mesh, {.min = {3.0, 1.0, 2.0}, .max = {3.4, 1.3, 2.2}});
}

TEST(BoxMeshGeneratorTransform, TiltsFacesOffTheCoordinatePlanes) {
  // An eighth of a turn about x moves the ymin face (y = 2) onto the plane
  // n . p = 2 with n = (0, cos 45, sin 45): rotation keeps the plane's distance
  // from the origin. Its triangles are no longer axis-aligned (D-65).
  constexpr double EIGHTH_TURN = std::numbers::pi / 4.0;
  const double cosine = std::cos(EIGHTH_TURN);
  const double sine = std::sin(EIGHTH_TURN);
  constexpr double EXPECTED_PLANE_DISTANCE = 2.0;
  constexpr double EXPECTED_VOLUME = 0.024;

  const ets::TetrahedralMesh mesh =
      ets::generateBoxMesh(transformedSpec({1.0, 0.0, 0.0}, EIGHTH_TURN, {0.0, 0.0, 0.0}));

  const std::optional<ets::RegionIndex> region = mesh.findRegion("ymin");
  ASSERT_TRUE(region.has_value());
  // value_or is safe here: the assertion above has already returned if empty.
  const ets::RegionIndex faceRegion = region.value_or(0);
  for (const ets::Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region != faceRegion) {
      continue;
    }
    for (const ets::NodeIndex node : triangle.nodes) {
      const ets::Vector3 &point = mesh.nodes()[node];
      EXPECT_NEAR((cosine * point.y) + (sine * point.z), EXPECTED_PLANE_DISTANCE,
                  POSITION_TOLERANCE);
    }
  }
  double totalVolume = 0.0;
  for (const ets::Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    totalVolume += tetrahedronVolume(mesh, tetrahedron);
  }
  EXPECT_NEAR(totalVolume, EXPECTED_VOLUME, EXPECTED_VOLUME * SUM_RELATIVE_TOLERANCE);
}

// A 0.4 m cube of 4 x 4 x 4 cells of 0.1 m, in two layers meeting at z = 0.2 m:
// 125 nodes, 27 of them interior, 9 of those on the interface between layers.
ets::BoxMeshSpec cubeSpec(std::optional<ets::BoxPerturbation> perturbation) {
  return ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "lower", .thickness = 0.2, .cells = 2},
                 {.name = "upper", .thickness = 0.2, .cells = 2}},
      .crossSectionSize = {0.4, 0.4},
      .crossSectionCells = {4, 4},
      .transform = std::nullopt,
      .perturbation = perturbation,
  };
}

constexpr double MAXIMUM_FRACTION = 0.2;
constexpr double CELL_EDGE = 0.1;
constexpr double INTERFACE_Z = 0.2;
constexpr std::uint64_t TEST_SEED = 7;

double distance(const ets::Vector3 &from, const ets::Vector3 &to) {
  const double dx = to.x - from.x;
  const double dy = to.y - from.y;
  const double dz = to.z - from.z;
  return std::sqrt((dx * dx) + (dy * dy) + (dz * dz));
}

bool onBoundary(const ets::Vector3 &node) {
  const auto atEdge = [](double value) { return value == 0.0 || value == 0.4; };
  return atEdge(node.x) || atEdge(node.y) || atEdge(node.z);
}

TEST(BoxMeshGeneratorPerturbation, MovesEveryInteriorNodeAndNoBoundaryNode) {
  constexpr std::size_t EXPECTED_MOVED_NODES = 27;
  constexpr std::size_t EXPECTED_FIXED_NODES = 98;
  const ets::TetrahedralMesh original = ets::generateBoxMesh(cubeSpec(std::nullopt));

  const ets::TetrahedralMesh perturbed = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = TEST_SEED}));

  ASSERT_EQ(perturbed.nodes().size(), original.nodes().size());
  std::size_t moved = 0;
  std::size_t fixed = 0;
  for (std::size_t node = 0; node < original.nodes().size(); ++node) {
    const bool boundary = onBoundary(original.nodes()[node]);
    const double shift = distance(original.nodes()[node], perturbed.nodes()[node]);
    if (boundary) {
      ++fixed;
      EXPECT_EQ(shift, 0.0) << "boundary node " << node << " moved";
    } else if (shift > 0.0) {
      ++moved;
    }
  }
  EXPECT_EQ(moved, EXPECTED_MOVED_NODES);
  EXPECT_EQ(fixed, EXPECTED_FIXED_NODES);
}

TEST(BoxMeshGeneratorPerturbation, KeepsEveryDisplacementWithinTheLimit) {
  // At most 0.2 x 0.1 m; the largest of 27 random moves should use more than
  // half of that range, so the limit isn't met by moving almost nothing.
  constexpr double LIMIT = MAXIMUM_FRACTION * CELL_EDGE;
  const ets::TetrahedralMesh original = ets::generateBoxMesh(cubeSpec(std::nullopt));

  const ets::TetrahedralMesh perturbed = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = TEST_SEED}));

  double largest = 0.0;
  for (std::size_t node = 0; node < original.nodes().size(); ++node) {
    const double shift = distance(original.nodes()[node], perturbed.nodes()[node]);
    EXPECT_LE(shift, LIMIT * (1.0 + 1e-12));
    largest = std::max(largest, shift);
  }
  EXPECT_GT(largest, LIMIT / 2.0);
}

TEST(BoxMeshGeneratorPerturbation, MovesInterfaceNodesOnlyWithinTheInterface) {
  constexpr std::size_t EXPECTED_MOVED_INTERFACE_NODES = 9;
  const ets::TetrahedralMesh original = ets::generateBoxMesh(cubeSpec(std::nullopt));

  const ets::TetrahedralMesh perturbed = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = TEST_SEED}));

  std::size_t movedInPlane = 0;
  for (std::size_t node = 0; node < original.nodes().size(); ++node) {
    const ets::Vector3 &before = original.nodes()[node];
    if (before.z != INTERFACE_Z || onBoundary(before)) {
      continue;
    }
    const ets::Vector3 &after = perturbed.nodes()[node];
    EXPECT_EQ(after.z, INTERFACE_Z) << "interface node " << node << " left the interface";
    if (after.x != before.x || after.y != before.y) {
      ++movedInPlane;
    }
  }
  EXPECT_EQ(movedInPlane, EXPECTED_MOVED_INTERFACE_NODES);
}

TEST(BoxMeshGeneratorPerturbation, GivesTheSameMeshForTheSameSeed) {
  const ets::BoxPerturbation perturbation{.fraction = MAXIMUM_FRACTION, .seed = TEST_SEED};

  const ets::TetrahedralMesh original = ets::generateBoxMesh(cubeSpec(std::nullopt));

  const ets::TetrahedralMesh first = ets::generateBoxMesh(cubeSpec(perturbation));
  const ets::TetrahedralMesh second = ets::generateBoxMesh(cubeSpec(perturbation));

  ASSERT_EQ(first.nodes().size(), second.nodes().size());
  std::size_t moved = 0;
  for (std::size_t node = 0; node < first.nodes().size(); ++node) {
    EXPECT_EQ(distance(first.nodes()[node], second.nodes()[node]), 0.0);
    if (distance(original.nodes()[node], first.nodes()[node]) > 0.0) {
      ++moved;
    }
  }
  EXPECT_EQ(moved, 27U);
}

TEST(BoxMeshGeneratorPerturbation, GivesADifferentMeshForADifferentSeed) {
  constexpr std::uint64_t OTHER_SEED = 8;

  const ets::TetrahedralMesh first = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = TEST_SEED}));
  const ets::TetrahedralMesh second = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = OTHER_SEED}));

  std::size_t differing = 0;
  for (std::size_t node = 0; node < first.nodes().size(); ++node) {
    if (distance(first.nodes()[node], second.nodes()[node]) > 0.0) {
      ++differing;
    }
  }
  EXPECT_EQ(differing, 27U);
}

TEST(BoxMeshGeneratorPerturbation, MovesNothingForAZeroFractionButSomethingForASmallOne) {
  constexpr double SMALL_FRACTION = 0.01;
  const ets::TetrahedralMesh original = ets::generateBoxMesh(cubeSpec(std::nullopt));

  const ets::TetrahedralMesh zero =
      ets::generateBoxMesh(cubeSpec(ets::BoxPerturbation{.fraction = 0.0, .seed = TEST_SEED}));
  const ets::TetrahedralMesh small = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = SMALL_FRACTION, .seed = TEST_SEED}));

  std::size_t movedBySmall = 0;
  for (std::size_t node = 0; node < original.nodes().size(); ++node) {
    EXPECT_EQ(distance(original.nodes()[node], zero.nodes()[node]), 0.0);
    if (distance(original.nodes()[node], small.nodes()[node]) > 0.0) {
      ++movedBySmall;
    }
  }
  EXPECT_EQ(movedBySmall, 27U);
}

TEST(BoxMeshGeneratorPerturbation, ReproducesARecordedPositionForAFixedSeed) {
  // A recorded value, not derived: it pins down D-82's promise that a seed gives
  // the same mesh on every platform. Node 31 is the first interior node,
  // unperturbed at (0.1, 0.1, 0.1). Recorded with GCC 13 and Clang 18, which
  // agree to the last bit. If this changes, meshes from old seeds have changed.
  constexpr std::uint64_t RECORDED_SEED = 42;
  constexpr std::size_t FIRST_INTERIOR_NODE = 31;
  constexpr double EXPECTED_X = 0.11020622131818156;
  constexpr double EXPECTED_Y = 0.1055612557541879;
  constexpr double EXPECTED_Z = 0.11008580802992107;

  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = RECORDED_SEED}));

  // Exact comparison on purpose: the promise is bit-identical meshes, and a
  // last-bit change (for example, a different double conversion) breaks it.
  const ets::Vector3 &node = mesh.nodes()[FIRST_INTERIOR_NODE];
  EXPECT_EQ(node.x, EXPECTED_X);
  EXPECT_EQ(node.y, EXPECTED_Y);
  EXPECT_EQ(node.z, EXPECTED_Z);
}

TEST(BoxMeshGeneratorPerturbation, PerturbsInTheBoxFrameBeforeTheTransform) {
  // A quarter turn about x maps (x, y, z) to (x, -z, y), so the interface
  // z = 0.2 becomes y = -0.2. Interface nodes stay on it only if they were
  // perturbed in the box's own frame, before the rotation.
  constexpr double ROTATED_INTERFACE_Y = -0.2;
  ets::BoxMeshSpec spec =
      cubeSpec(ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = TEST_SEED});
  spec.transform = ets::BoxTransform{.rotationAxis = {1.0, 0.0, 0.0},
                                     .rotationAngle = QUARTER_TURN,
                                     .translation = {0.0, 0.0, 0.0}};
  const ets::TetrahedralMesh original = ets::generateBoxMesh(cubeSpec(std::nullopt));

  const ets::TetrahedralMesh rotated = ets::generateBoxMesh(spec);

  std::size_t movedInPlane = 0;
  for (std::size_t node = 0; node < original.nodes().size(); ++node) {
    const ets::Vector3 &before = original.nodes()[node];
    if (before.z != INTERFACE_Z || onBoundary(before)) {
      continue;
    }
    const ets::Vector3 &after = rotated.nodes()[node];
    EXPECT_NEAR(after.y, ROTATED_INTERFACE_Y, POSITION_TOLERANCE);
    // Unperturbed, the rotation would put this node at (x, -0.2, y).
    if (std::abs(after.x - before.x) > POSITION_TOLERANCE ||
        std::abs(after.z - before.y) > POSITION_TOLERANCE) {
      ++movedInPlane;
    }
  }
  EXPECT_EQ(movedInPlane, 9U);
}

TEST(BoxMeshGeneratorPerturbation, KeepsStretchedCellsValidAndTheVolumeUnchangedForManySeeds) {
  // Cells 10 mm thick and 333 mm wide: the smallest edge sets the limit, so
  // elements can't invert. Boundary nodes don't move, so the volume is fixed.
  constexpr std::uint64_t SEED_COUNT = 100;
  constexpr double EXPECTED_VOLUME = 0.01; // 1 m x 1 m x 0.01 m
  ets::BoxMeshSpec spec = cubeSpec(std::nullopt);
  spec.layers = {{.name = "thin", .thickness = 0.01, .cells = 2}};
  spec.crossSectionSize = {1.0, 1.0};
  spec.crossSectionCells = {3, 3};

  const ets::TetrahedralMesh original = ets::generateBoxMesh(spec);
  for (std::uint64_t seed = 0; seed < SEED_COUNT; ++seed) {
    spec.perturbation = ets::BoxPerturbation{.fraction = MAXIMUM_FRACTION, .seed = seed};
    const ets::TetrahedralMesh mesh = ets::generateBoxMesh(spec);
    // 2 x 2 x 1 interior nodes, all moved.
    std::size_t moved = 0;
    for (std::size_t node = 0; node < original.nodes().size(); ++node) {
      if (distance(original.nodes()[node], mesh.nodes()[node]) > 0.0) {
        ++moved;
      }
    }
    EXPECT_EQ(moved, 4U) << "seed " << seed;
    double totalVolume = 0.0;
    for (const ets::Tetrahedron &tetrahedron : mesh.tetrahedra()) {
      totalVolume += tetrahedronVolume(mesh, tetrahedron);
    }
    EXPECT_NEAR(totalVolume, EXPECTED_VOLUME, EXPECTED_VOLUME * SUM_RELATIVE_TOLERANCE)
        << "seed " << seed;
  }
}

} // namespace
