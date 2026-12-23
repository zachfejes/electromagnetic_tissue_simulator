// Careful nesting (D-163): uniform refinement that keeps every node and places new surface nodes
// on the exact surfaces. Checked on hand-built meshes whose refined nodes can be written out.

#include "NestedRefinement.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/MeshValidationError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using ets::Region;
using ets::RegionKind;
using ets::TetrahedralMesh;
using ets::Tetrahedron;
using ets::Triangle;
using ets::Vector3;
using ets::test::refineNested;
using ets::test::SurfaceProjection;

const std::map<std::string, SurfaceProjection> NO_PROJECTIONS{};

// Volumes and positions here are sums and products of a few numbers of order 1, so rounding
// leaves them within a few units in the last place (about 1e-16) of the exact values.
constexpr double ROUNDING_TOLERANCE = 1e-14;

// The tetrahedron (0, 0, 0), (2, 0, 0), (0, 3, 0), (0, 0, 4), of volume 2 · 3 · 4 / 6 = 4 m³, in
// region "solid".
TetrahedralMesh oneTetrahedron() {
  return {{{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {0.0, 3.0, 0.0}, {0.0, 0.0, 4.0}},
          {{{0, 1, 2, 3}, 0}},
          {},
          {{"solid", RegionKind::Volume, {}}}};
}

// oneTetrahedron() with two surface regions: "base", the face (0, 1, 2) on z = 0, and "side",
// the face (0, 1, 3) on y = 0.
TetrahedralMesh oneTetrahedronWithFaces() {
  return {{{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {0.0, 3.0, 0.0}, {0.0, 0.0, 4.0}},
          {{{0, 1, 2, 3}, 0}},
          {{{0, 1, 2}, 1}, {{0, 1, 3}, 2}},
          {{"solid", RegionKind::Volume, {}},
           {"base", RegionKind::Surface, {}},
           {"side", RegionKind::Surface, {}}}};
}

// oneTetrahedron() with one surface region, "curved", holding the faces (0, 1, 2) and (0, 1, 3):
// all four nodes lie on it, but the edge 2–3 cuts through the solid.
TetrahedralMesh oneTetrahedronWithChord() {
  return {{{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {0.0, 3.0, 0.0}, {0.0, 0.0, 4.0}},
          {{{0, 1, 2, 3}, 0}},
          {{{0, 1, 2}, 1}, {{0, 1, 3}, 1}},
          {{"solid", RegionKind::Volume, {}}, {"curved", RegionKind::Surface, {}}}};
}

// Two tetrahedra sharing the face (1, 2, 3): "lower" (0, 1, 2, 3) and "upper" (2, 1, 4, 3), both
// positively oriented, with 5 nodes and 9 edges. "upper" lists the shared edge 1–2 the other way
// round, as meshes from Gmsh do, so a new node must be found whichever way an edge is visited.
TetrahedralMesh twoTetrahedra() {
  return {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}},
          {{{0, 1, 2, 3}, 0}, {{2, 1, 4, 3}, 1}},
          {},
          {{"lower", RegionKind::Volume, {}}, {"upper", RegionKind::Volume, {}}}};
}

// The signed volume of a tetrahedron, (b − a) · ((c − a) × (d − a)) / 6, in m³.
double signedVolume(const TetrahedralMesh &mesh, const Tetrahedron &tetrahedron) {
  const Vector3 &a = mesh.nodes()[tetrahedron.nodes[0]];
  const Vector3 &b = mesh.nodes()[tetrahedron.nodes[1]];
  const Vector3 &c = mesh.nodes()[tetrahedron.nodes[2]];
  const Vector3 &d = mesh.nodes()[tetrahedron.nodes[3]];
  const Vector3 ab{b.x - a.x, b.y - a.y, b.z - a.z};
  const Vector3 ac{c.x - a.x, c.y - a.y, c.z - a.z};
  const Vector3 ad{d.x - a.x, d.y - a.y, d.z - a.z};
  return (ab.x * ((ac.y * ad.z) - (ac.z * ad.y)) + ab.y * ((ac.z * ad.x) - (ac.x * ad.z)) +
          ab.z * ((ac.x * ad.y) - (ac.y * ad.x))) /
         6.0;
}

// A position as an array, so lists of positions can be compared with GoogleMock's matchers.
using Coordinates = std::array<double, 3>;

// The positions of the nodes the refinement added, after the coarse mesh's `coarseNodeCount`.
std::vector<Coordinates> newNodePositions(const TetrahedralMesh &refined,
                                          std::size_t coarseNodeCount) {
  std::vector<Coordinates> positions;
  for (std::size_t node = coarseNodeCount; node < refined.nodes().size(); ++node) {
    const Vector3 &position = refined.nodes()[node];
    positions.push_back({position.x, position.y, position.z});
  }
  return positions;
}

// The corner positions of each triangle in the surface region `name`.
std::vector<std::vector<Coordinates>> trianglesIn(const TetrahedralMesh &mesh,
                                                  const std::string &name) {
  std::vector<std::vector<Coordinates>> triangles;
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (mesh.regions()[triangle.region].name == name) {
      std::vector<Coordinates> corners;
      for (const auto node : triangle.nodes) {
        const Vector3 &position = mesh.nodes()[node];
        corners.push_back({position.x, position.y, position.z});
      }
      triangles.push_back(corners);
    }
  }
  return triangles;
}

void expectSamePosition(const Vector3 &actual, const Vector3 &expected) {
  EXPECT_EQ(actual.x, expected.x);
  EXPECT_EQ(actual.y, expected.y);
  EXPECT_EQ(actual.z, expected.z);
}

TEST(RefineNestedNodes, KeepsEveryCoarseNodeAtItsIndexAndPosition) {
  const std::array<Vector3, 5> expectedCoarseNodes{
      {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}}};

  const TetrahedralMesh refined = refineNested(twoTetrahedra(), NO_PROJECTIONS);

  ASSERT_GE(refined.nodes().size(), expectedCoarseNodes.size());
  for (std::size_t node = 0; node < expectedCoarseNodes.size(); ++node) {
    expectSamePosition(refined.nodes()[node], expectedCoarseNodes[node]);
  }
}

TEST(RefineNestedTetrahedra, SplitsEachTetrahedronIntoEightOfAnEighthOfItsVolume) {
  constexpr std::size_t EXPECTED_CHILDREN = 8;
  constexpr double EXPECTED_CHILD_VOLUME = 0.5;

  const TetrahedralMesh refined = refineNested(oneTetrahedron(), NO_PROJECTIONS);

  ASSERT_EQ(refined.tetrahedra().size(), EXPECTED_CHILDREN);
  for (const Tetrahedron &child : refined.tetrahedra()) {
    EXPECT_NEAR(signedVolume(refined, child), EXPECTED_CHILD_VOLUME, ROUNDING_TOLERANCE);
  }
}

TEST(RefineNestedNodes, AddsOneNodeAtTheMidpointOfEveryEdgeSharedByItsTetrahedra) {
  constexpr std::size_t COARSE_NODE_COUNT = 5;
  // The midpoints of the 9 edges: 0–1, 0–2, 0–3, 1–2, 1–3, 2–3, 1–4, 2–4, 3–4.
  const std::vector<Coordinates> expectedMidpoints{
      {0.5, 0.0, 0.0}, {0.0, 0.5, 0.0}, {0.0, 0.0, 0.5}, {0.5, 0.5, 0.0}, {0.5, 0.0, 0.5},
      {0.0, 0.5, 0.5}, {1.0, 0.5, 0.5}, {0.5, 1.0, 0.5}, {0.5, 0.5, 1.0}};

  const TetrahedralMesh refined = refineNested(twoTetrahedra(), NO_PROJECTIONS);

  EXPECT_THAT(newNodePositions(refined, COARSE_NODE_COUNT),
              ::testing::UnorderedElementsAreArray(expectedMidpoints));
}

TEST(RefineNestedTetrahedra, PutsEachChildInItsParentsRegion) {
  // "lower" lies below the shared face's plane x + y + z = 1, "upper" above it, so a child's
  // centroid tells which parent it came from.
  const std::string lowerRegion = "lower";
  const std::string upperRegion = "upper";
  constexpr double SHARED_FACE_LEVEL = 1.0;

  const TetrahedralMesh refined = refineNested(twoTetrahedra(), NO_PROJECTIONS);

  for (const Tetrahedron &child : refined.tetrahedra()) {
    double centroidLevel = 0.0;
    for (const auto node : child.nodes) {
      const Vector3 &position = refined.nodes()[node];
      centroidLevel += (position.x + position.y + position.z) / 4.0;
    }
    const std::string &expectedRegion =
        centroidLevel < SHARED_FACE_LEVEL ? lowerRegion : upperRegion;
    EXPECT_EQ(refined.regions()[child.region].name, expectedRegion);
  }
}

TEST(RefineNestedTriangles, SplitsEachBoundaryTriangleIntoFourInItsRegion) {
  using ::testing::UnorderedElementsAre;
  const TetrahedralMesh refined = refineNested(oneTetrahedronWithFaces(), NO_PROJECTIONS);

  EXPECT_THAT(trianglesIn(refined, "base"),
              UnorderedElementsAre(
                  UnorderedElementsAre(Coordinates{0.0, 0.0, 0.0}, Coordinates{1.0, 0.0, 0.0},
                                       Coordinates{0.0, 1.5, 0.0}),
                  UnorderedElementsAre(Coordinates{1.0, 0.0, 0.0}, Coordinates{2.0, 0.0, 0.0},
                                       Coordinates{1.0, 1.5, 0.0}),
                  UnorderedElementsAre(Coordinates{0.0, 1.5, 0.0}, Coordinates{1.0, 1.5, 0.0},
                                       Coordinates{0.0, 3.0, 0.0}),
                  UnorderedElementsAre(Coordinates{1.0, 0.0, 0.0}, Coordinates{1.0, 1.5, 0.0},
                                       Coordinates{0.0, 1.5, 0.0})));
  EXPECT_THAT(trianglesIn(refined, "side"),
              UnorderedElementsAre(
                  UnorderedElementsAre(Coordinates{0.0, 0.0, 0.0}, Coordinates{1.0, 0.0, 0.0},
                                       Coordinates{0.0, 0.0, 2.0}),
                  UnorderedElementsAre(Coordinates{1.0, 0.0, 0.0}, Coordinates{2.0, 0.0, 0.0},
                                       Coordinates{1.0, 0.0, 2.0}),
                  UnorderedElementsAre(Coordinates{0.0, 0.0, 2.0}, Coordinates{1.0, 0.0, 2.0},
                                       Coordinates{0.0, 0.0, 4.0}),
                  UnorderedElementsAre(Coordinates{1.0, 0.0, 0.0}, Coordinates{1.0, 0.0, 2.0},
                                       Coordinates{0.0, 0.0, 2.0})));
}

// A projection for the tests: moves a point to the plane z = -0.25 m, below the "base" face,
// keeping x and y.
Vector3 ontoLoweredBase(const Vector3 &point) { return {point.x, point.y, -0.25}; }

TEST(RefineNestedProjection, MovesNewNodesOnEdgesOfAProjectedSurfaceOntoIt) {
  constexpr std::size_t COARSE_NODE_COUNT = 4;
  // The midpoints of base edges 0–1, 0–2 and 1–2, moved to z = -0.25.
  const std::vector<Coordinates> expectedProjected{
      {1.0, 0.0, -0.25}, {0.0, 1.5, -0.25}, {1.0, 1.5, -0.25}};

  const TetrahedralMesh refined =
      refineNested(oneTetrahedronWithFaces(), {{"base", ontoLoweredBase}});

  EXPECT_THAT(newNodePositions(refined, COARSE_NODE_COUNT),
              ::testing::IsSupersetOf(expectedProjected));
}

// A projection for the tests: moves a point by 0.125 m along each axis.
Vector3 nudged(const Vector3 &point) { return {point.x + 0.125, point.y + 0.125, point.z + 0.125}; }

TEST(RefineNestedProjection, LeavesTheNodeOnAChordOfAProjectedSurfaceAtItsMidpoint) {
  constexpr std::size_t COARSE_NODE_COUNT = 4;
  // The midpoint of the chord 2–3, between (0, 3, 0) and (0, 0, 4).
  const Coordinates chordMidpoint{0.0, 1.5, 2.0};

  const TetrahedralMesh refined = refineNested(oneTetrahedronWithChord(), {{"curved", nudged}});

  EXPECT_THAT(newNodePositions(refined, COARSE_NODE_COUNT), ::testing::Contains(chordMidpoint));
}

TEST(RefineNestedRejects, AProjectionForARegionTheMeshLacks) {
  const TetrahedralMesh mesh = oneTetrahedronWithFaces();

  EXPECT_THAT([&] { static_cast<void>(refineNested(mesh, {{"lid", ontoLoweredBase}})); },
              ::testing::ThrowsMessage<std::invalid_argument>(::testing::HasSubstr("\"lid\"")));
}

TEST(RefineNestedRejects, AProjectionForAVolumeRegion) {
  const TetrahedralMesh mesh = oneTetrahedronWithFaces();

  EXPECT_THAT([&] { static_cast<void>(refineNested(mesh, {{"solid", ontoLoweredBase}})); },
              ::testing::ThrowsMessage<std::invalid_argument>(::testing::HasSubstr("\"solid\"")));
}

TEST(RefineNestedRejects, AnEdgeOnTwoProjectedSurfaces) {
  // "base" and "side" share the edge 0–1, whose new node can go onto only one surface.
  const TetrahedralMesh mesh = oneTetrahedronWithFaces();

  EXPECT_THAT(
      [&] { static_cast<void>(refineNested(mesh, {{"base", ontoLoweredBase}, {"side", nudged}})); },
      ::testing::ThrowsMessage<std::invalid_argument>(
          ::testing::AllOf(::testing::HasSubstr("\"base\""), ::testing::HasSubstr("\"side\""))));
}

// A projection for the tests that folds the mesh: moves a point to the plane z = 6 m, beyond the
// corner (0, 0, 4) opposite the "base" face.
Vector3 beyondTheOppositeCorner(const Vector3 &point) { return {point.x, point.y, 6.0}; }

TEST(RefineNestedRejects, AProjectionThatTurnsAChildInsideOut) {
  const TetrahedralMesh mesh = oneTetrahedronWithFaces();

  try {
    static_cast<void>(refineNested(mesh, {{"base", beyondTheOppositeCorner}}));
    FAIL() << "expected MeshValidationError";
  } catch (const ets::MeshValidationError &error) {
    EXPECT_EQ(error.reason(), ets::MeshValidationError::Reason::InvertedTetrahedron);
  }
}

struct ShortestDiagonalCase {
  const char *name;
  std::array<Vector3, 4> corners; // positively oriented
};

class RefineNestedOctahedron : public ::testing::TestWithParam<ShortestDiagonalCase> {};

TEST_P(RefineNestedOctahedron, IsCutAlongItsShortestDiagonal) {
  // The midpoints of the opposite edges (0, 0, 0)–(1, 1, 1) and (1, 0, 0)–(0, 1, 0): 0.5 m apart,
  // against √5/2 m for the octahedron's other two diagonals.
  const Coordinates diagonalStart{0.5, 0.5, 0.5};
  const Coordinates diagonalEnd{0.5, 0.5, 0.0};
  constexpr std::size_t TETRAHEDRA_AROUND_DIAGONAL = 4;
  const ShortestDiagonalCase &input = GetParam();
  const TetrahedralMesh mesh{{input.corners.begin(), input.corners.end()},
                             {{{0, 1, 2, 3}, 0}},
                             {},
                             {{"solid", RegionKind::Volume, {}}}};

  const TetrahedralMesh refined = refineNested(mesh, NO_PROJECTIONS);

  const auto isAt = [&](ets::NodeIndex node, const Coordinates &position) {
    const Vector3 &actual = refined.nodes()[node];
    return Coordinates{actual.x, actual.y, actual.z} == position;
  };
  std::size_t aroundDiagonal = 0;
  for (const Tetrahedron &child : refined.tetrahedra()) {
    const bool hasStart =
        std::ranges::any_of(child.nodes, [&](auto node) { return isAt(node, diagonalStart); });
    const bool hasEnd =
        std::ranges::any_of(child.nodes, [&](auto node) { return isAt(node, diagonalEnd); });
    aroundDiagonal += hasStart && hasEnd ? 1 : 0;
  }
  EXPECT_EQ(aroundDiagonal, TETRAHEDRA_AROUND_DIAGONAL);
}

// The same tetrahedron with its corners in three orders, so the short diagonal joins the
// midpoints of local edges 0–1 and 2–3, 0–2 and 1–3, or 0–3 and 1–2. Each order is an even
// permutation of the others, so all three are positively oriented.
INSTANTIATE_TEST_SUITE_P(
    Cases, RefineNestedOctahedron,
    ::testing::Values(
        ShortestDiagonalCase{
            "Edges01And23", {{{0.0, 0.0, 0.0}, {1.0, 1.0, 1.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}}}},
        ShortestDiagonalCase{
            "Edges02And13", {{{0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {1.0, 1.0, 1.0}, {1.0, 0.0, 0.0}}}},
        ShortestDiagonalCase{
            "Edges03And12",
            {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {1.0, 1.0, 1.0}}}}),
    [](const ::testing::TestParamInfo<ShortestDiagonalCase> &testCase) {
      return std::string(testCase.param.name);
    });

} // namespace
