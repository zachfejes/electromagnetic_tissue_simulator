// Careful nesting (D-163): uniform refinement that keeps every node and places new surface nodes
// on the exact surfaces. Checked on hand-built meshes whose refined nodes can be written out.

#include "NestedRefinement.hpp"

#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <map>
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

// Two tetrahedra sharing the face (1, 2, 3): "lower" (0, 1, 2, 3) and "upper" (1, 2, 3, 4), both
// positively oriented, with 5 nodes and 9 edges.
TetrahedralMesh twoTetrahedra() {
  return {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}},
          {{{0, 1, 2, 3}, 0}, {{1, 2, 3, 4}, 1}},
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

} // namespace
