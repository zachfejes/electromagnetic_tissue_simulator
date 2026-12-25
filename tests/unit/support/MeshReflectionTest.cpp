// Mirroring a mesh across a coordinate plane (D-165), checked on a two-tetrahedron wedge whose
// mirrored nodes, elements and regions can be written out.

#include "MeshReflection.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using ets::RegionKind;
using ets::TetrahedralMesh;
using ets::Vector3;
using ets::test::PlaneNormal;
using ets::test::reflectAcrossPlane;

// The wedge's positions are small integers; negating one coordinate is exact.
constexpr double EXACT = 0.0;

// Moves a point written for the plane x = 0 onto the plane `normal` = 0 by a cyclic permutation
// of the coordinates, a rotation, so elements keep their orientation.
Vector3 rotatedFor(PlaneNormal normal, const Vector3 &point) {
  switch (normal) {
  case PlaneNormal::X:
    return point;
  case PlaneNormal::Y:
    return {point.z, point.x, point.y};
  case PlaneNormal::Z:
    return {point.y, point.z, point.x};
  }
  return point;
}

// Two tetrahedra on one side of the plane `normal` = 0. Written for x = 0, nodes 1, 2 and 4 lie
// on the plane and nodes 0 and 3 off it:
//   0 (1, 0, 0), 1 (0, 0, 0), 2 (0, 1, 0), 3 (1, 1, 1), 4 (0, 0, 1);
// "solid-a" is the tetrahedron (1, 2, 4, 0) and "solid-b" (2, 4, 0, 3), sharing the face
// (2, 4, 0); "mirror" is the face (1, 2, 4) on the plane, and "outer" the face (0, 2, 3). The
// regions are listed as "solid-a", "mirror", "solid-b", "outer", so removing "mirror" moves the
// regions after it, of both kinds, down by one.
TetrahedralMesh wedge(PlaneNormal normal) {
  const std::vector<Vector3> forX{
      {1.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {1.0, 1.0, 1.0}, {0.0, 0.0, 1.0}};
  std::vector<Vector3> nodes;
  nodes.reserve(forX.size());
  for (const Vector3 &point : forX) {
    nodes.push_back(rotatedFor(normal, point));
  }
  return {nodes,
          {{{1, 2, 4, 0}, 0}, {{2, 4, 0, 3}, 2}},
          {{{1, 2, 4}, 1}, {{0, 2, 3}, 3}},
          {{"solid-a", RegionKind::Volume, {}},
           {"mirror", RegionKind::Surface, {}},
           {"solid-b", RegionKind::Volume, {}},
           {"outer", RegionKind::Surface, {}}}};
}

// Two tetrahedra on either side of the plane `normal` = 0, sharing the face "mirror" on it.
// Written for x = 0: nodes 0 (0, 0, 0), 1 (0, 1, 0) and 2 (0, 0, 1) on the plane, 3 (1, 0, 0) on
// one side and 4 (-1, 0, 0) on the other.
TetrahedralMesh straddling(PlaneNormal normal) {
  const std::vector<Vector3> forX{
      {0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, {-1.0, 0.0, 0.0}};
  std::vector<Vector3> nodes;
  nodes.reserve(forX.size());
  for (const Vector3 &point : forX) {
    nodes.push_back(rotatedFor(normal, point));
  }
  return {nodes,
          {{{0, 1, 2, 3}, 0}, {{0, 2, 1, 4}, 0}},
          {{{0, 1, 2}, 1}},
          {{"solid", RegionKind::Volume, {}}, {"mirror", RegionKind::Surface, {}}}};
}

// wedge(PlaneNormal::X) with a third tetrahedron (2, 5, 4, 3) on the face (2, 4, 3), whose new
// node 5 (0, 1, 1) lies on the plane x = 0 but on no triangle of "mirror".
TetrahedralMesh wedgeWithAStrayPlaneNode() {
  return {{{1.0, 0.0, 0.0},
           {0.0, 0.0, 0.0},
           {0.0, 1.0, 0.0},
           {1.0, 1.0, 1.0},
           {0.0, 0.0, 1.0},
           {0.0, 1.0, 1.0}},
          {{{1, 2, 4, 0}, 0}, {{2, 4, 0, 3}, 2}, {{2, 5, 4, 3}, 2}},
          {{{1, 2, 4}, 1}, {{0, 2, 3}, 3}},
          {{"solid-a", RegionKind::Volume, {}},
           {"mirror", RegionKind::Surface, {}},
           {"solid-b", RegionKind::Volume, {}},
           {"outer", RegionKind::Surface, {}}}};
}

// One tetrahedron, (1, 0, 0), (2, 0, 0), (1, 1, 0), (1, 0, 1), in volume "solid", with no node on
// the plane x = 0: no check on the plane's nodes can reject it.
TetrahedralMesh tetrahedronOffThePlane() {
  return {{{1.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {1.0, 1.0, 0.0}, {1.0, 0.0, 1.0}},
          {{{0, 1, 2, 3}, 0}},
          {},
          {{"solid", RegionKind::Volume, {}}}};
}

struct NodesCase {
  const char *name;
  PlaneNormal normal;
  std::vector<Vector3> expectedNodes;
};

class ReflectAcrossPlaneNodes : public ::testing::TestWithParam<NodesCase> {};

TEST_P(ReflectAcrossPlaneNodes, AreTheOriginalsThenAMirrorOfEachNodeOffThePlane) {
  const NodesCase &input = GetParam();

  const TetrahedralMesh reflected = reflectAcrossPlane(wedge(input.normal), input.normal, "mirror");

  ASSERT_EQ(reflected.nodes().size(), input.expectedNodes.size());
  for (std::size_t node = 0; node < input.expectedNodes.size(); ++node) {
    EXPECT_NEAR(reflected.nodes()[node].x, input.expectedNodes.at(node).x, EXACT) << node;
    EXPECT_NEAR(reflected.nodes()[node].y, input.expectedNodes.at(node).y, EXACT) << node;
    EXPECT_NEAR(reflected.nodes()[node].z, input.expectedNodes.at(node).z, EXACT) << node;
  }
}

INSTANTIATE_TEST_SUITE_P(Planes, ReflectAcrossPlaneNodes,
                         ::testing::Values(NodesCase{"X",
                                                     PlaneNormal::X,
                                                     {{1.0, 0.0, 0.0},
                                                      {0.0, 0.0, 0.0},
                                                      {0.0, 1.0, 0.0},
                                                      {1.0, 1.0, 1.0},
                                                      {0.0, 0.0, 1.0},
                                                      {-1.0, 0.0, 0.0},
                                                      {-1.0, 1.0, 1.0}}},
                                           NodesCase{"Y",
                                                     PlaneNormal::Y,
                                                     {{0.0, 1.0, 0.0},
                                                      {0.0, 0.0, 0.0},
                                                      {0.0, 0.0, 1.0},
                                                      {1.0, 1.0, 1.0},
                                                      {1.0, 0.0, 0.0},
                                                      {0.0, -1.0, 0.0},
                                                      {1.0, -1.0, 1.0}}},
                                           NodesCase{"Z",
                                                     PlaneNormal::Z,
                                                     {{0.0, 0.0, 1.0},
                                                      {0.0, 0.0, 0.0},
                                                      {1.0, 0.0, 0.0},
                                                      {1.0, 1.0, 1.0},
                                                      {0.0, 1.0, 0.0},
                                                      {0.0, 0.0, -1.0},
                                                      {1.0, 1.0, -1.0}}}),
                         [](const ::testing::TestParamInfo<NodesCase> &testCase) {
                           return std::string(testCase.param.name);
                         });

// Each element as its corner nodes in ascending order and its region's name, so elements can be
// compared whatever order their corners are listed in.
template <typename Element>
std::vector<std::pair<std::vector<ets::NodeIndex>, std::string>>
sortedElements(const TetrahedralMesh &mesh, std::span<const Element> elements) {
  std::vector<std::pair<std::vector<ets::NodeIndex>, std::string>> result;
  for (const Element &element : elements) {
    std::vector<ets::NodeIndex> corners(element.nodes.begin(), element.nodes.end());
    std::ranges::sort(corners);
    result.emplace_back(corners, mesh.regions()[element.region].name);
  }
  return result;
}

using SortedElement = std::pair<std::vector<ets::NodeIndex>, std::string>;

TEST(ReflectAcrossPlaneTetrahedra, AreTheOriginalsAndAMirrorOfEachInItsRegion) {
  // The mirrors of off-plane nodes 0 and 3 are nodes 5 and 6.
  const std::vector<SortedElement> expectedTetrahedra{{{0, 1, 2, 4}, "solid-a"},
                                                      {{0, 2, 3, 4}, "solid-b"},
                                                      {{1, 2, 4, 5}, "solid-a"},
                                                      {{2, 4, 5, 6}, "solid-b"}};

  const TetrahedralMesh reflected =
      reflectAcrossPlane(wedge(PlaneNormal::X), PlaneNormal::X, "mirror");

  EXPECT_THAT(sortedElements(reflected, reflected.tetrahedra()),
              ::testing::UnorderedElementsAreArray(expectedTetrahedra));
}

TEST(ReflectAcrossPlaneRegions, AreTheOriginalsLessThePlaneRegion) {
  // The plane's triangles are inside the mirrored mesh, and the mesh rejects an empty region.
  const std::vector<std::string> expectedNames{"solid-a", "solid-b", "outer"};

  const TetrahedralMesh reflected =
      reflectAcrossPlane(wedge(PlaneNormal::X), PlaneNormal::X, "mirror");

  std::vector<std::string> names;
  for (const ets::Region &region : reflected.regions()) {
    names.push_back(region.name);
  }
  EXPECT_EQ(names, expectedNames);
}

TEST(ReflectAcrossPlaneTriangles, AreTheOtherSurfacesAndTheirMirrors) {
  // "outer" (0, 2, 3) and its mirror (5, 2, 6); the plane's own triangle is gone.
  const std::vector<SortedElement> expectedTriangles{{{0, 2, 3}, "outer"}, {{2, 5, 6}, "outer"}};

  const TetrahedralMesh reflected =
      reflectAcrossPlane(wedge(PlaneNormal::X), PlaneNormal::X, "mirror");

  EXPECT_THAT(sortedElements(reflected, reflected.boundaryTriangles()),
              ::testing::UnorderedElementsAreArray(expectedTriangles));
}

TEST(ReflectAcrossPlaneNodes, OnThePlaneToWithinRoundingAreShared) {
  // The wedge's three plane nodes moved 1e-13 m off x = 0, as Gmsh leaves nodes on a coordinate
  // plane a few units in the last place away from it.
  const TetrahedralMesh nudged{
      {{1.0, 0.0, 0.0}, {1e-13, 0.0, 0.0}, {-1e-13, 1.0, 0.0}, {1.0, 1.0, 1.0}, {1e-13, 0.0, 1.0}},
      {{{1, 2, 4, 0}, 0}, {{2, 4, 0, 3}, 2}},
      {{{1, 2, 4}, 1}, {{0, 2, 3}, 3}},
      {{"solid-a", RegionKind::Volume, {}},
       {"mirror", RegionKind::Surface, {}},
       {"solid-b", RegionKind::Volume, {}},
       {"outer", RegionKind::Surface, {}}}};
  // The five nodes and the mirrors of the two off the plane.
  constexpr std::size_t EXPECTED_NODE_COUNT = 7;

  EXPECT_EQ(reflectAcrossPlane(nudged, PlaneNormal::X, "mirror").nodes().size(),
            EXPECTED_NODE_COUNT);
}

struct StretchedCase {
  const char *name;
  double yScale;
  double zScale;
};

class ReflectAcrossPlaneTolerance : public ::testing::TestWithParam<StretchedCase> {};

TEST_P(ReflectAcrossPlaneTolerance, ScalesWithTheMeshsLargestCoordinateInAnyDirection) {
  // The wedge stretched 1000-fold along y or z, its plane nodes 1e-7 m off x = 0: 1e-10 of the
  // largest coordinate, so on the plane, though 1e-7 of the wedge's extent along x.
  const StretchedCase &input = GetParam();
  const double ys = input.yScale;
  const double zs = input.zScale;
  const TetrahedralMesh stretched{
      {{1.0, 0.0, 0.0}, {1e-7, 0.0, 0.0}, {1e-7, ys, 0.0}, {1.0, ys, zs}, {1e-7, 0.0, zs}},
      {{{1, 2, 4, 0}, 0}, {{2, 4, 0, 3}, 2}},
      {{{1, 2, 4}, 1}, {{0, 2, 3}, 3}},
      {{"solid-a", RegionKind::Volume, {}},
       {"mirror", RegionKind::Surface, {}},
       {"solid-b", RegionKind::Volume, {}},
       {"outer", RegionKind::Surface, {}}}};
  constexpr std::size_t EXPECTED_NODE_COUNT = 7;

  EXPECT_EQ(reflectAcrossPlane(stretched, PlaneNormal::X, "mirror").nodes().size(),
            EXPECTED_NODE_COUNT);
}

INSTANTIATE_TEST_SUITE_P(Stretches, ReflectAcrossPlaneTolerance,
                         ::testing::Values(StretchedCase{"AlongY", 1000.0, 1.0},
                                           StretchedCase{"AlongZ", 1.0, 1000.0}),
                         [](const ::testing::TestParamInfo<StretchedCase> &testCase) {
                           return std::string(testCase.param.name);
                         });

TEST(ReflectAcrossPlaneRenaming, PutsTheMirroredTrianglesOfARenamedSurfaceInItsNewRegion) {
  // "outer" (0, 2, 3) keeps its region; its mirror (5, 2, 6) goes to "outer-mirror", as a mirror
  // electrode held at the opposite voltage would need.
  const std::vector<SortedElement> expectedTriangles{{{0, 2, 3}, "outer"},
                                                     {{2, 5, 6}, "outer-mirror"}};

  const TetrahedralMesh reflected = reflectAcrossPlane(wedge(PlaneNormal::X), PlaneNormal::X,
                                                       "mirror", {{"outer", "outer-mirror"}});

  EXPECT_THAT(sortedElements(reflected, reflected.boundaryTriangles()),
              ::testing::UnorderedElementsAreArray(expectedTriangles));
}

TEST(ReflectAcrossPlaneRenaming, PutsTheMirroredTetrahedraOfARenamedVolumeInItsNewRegion) {
  // "solid-b" (0, 2, 3, 4) keeps its region; its mirror (2, 4, 5, 6) goes to "solid-b-mirror".
  // "solid-a" is not renamed, so its mirror stays in it.
  const std::vector<SortedElement> expectedTetrahedra{{{0, 1, 2, 4}, "solid-a"},
                                                      {{0, 2, 3, 4}, "solid-b"},
                                                      {{1, 2, 4, 5}, "solid-a"},
                                                      {{2, 4, 5, 6}, "solid-b-mirror"}};

  const TetrahedralMesh reflected = reflectAcrossPlane(wedge(PlaneNormal::X), PlaneNormal::X,
                                                       "mirror", {{"solid-b", "solid-b-mirror"}});

  EXPECT_THAT(sortedElements(reflected, reflected.tetrahedra()),
              ::testing::UnorderedElementsAreArray(expectedTetrahedra));
}

struct RejectedCase {
  const char *name;
  std::function<TetrahedralMesh()> mesh;
  PlaneNormal normal;
  std::string planeRegion;
  std::map<std::string, std::string> mirrorRegionNames = {};
};

class ReflectAcrossPlaneRejects : public ::testing::TestWithParam<RejectedCase> {};

TEST_P(ReflectAcrossPlaneRejects, APlaneRegionItCannotMirrorAcross) {
  const RejectedCase &input = GetParam();
  const TetrahedralMesh mesh = input.mesh();

  EXPECT_THROW(static_cast<void>(reflectAcrossPlane(mesh, input.normal, input.planeRegion,
                                                    input.mirrorRegionNames)),
               std::invalid_argument);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, ReflectAcrossPlaneRejects,
    ::testing::Values(RejectedCase{"MissingRegion", [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::X, "nowhere"},
                      RejectedCase{"VolumeRegion", tetrahedronOffThePlane, PlaneNormal::X, "solid"},
                      // "outer" has node 0 at 1 m from the plane.
                      RejectedCase{"OffPlaneRegionX", [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::X, "outer"},
                      RejectedCase{"OffPlaneRegionY", [] { return wedge(PlaneNormal::Y); },
                                   PlaneNormal::Y, "outer"},
                      RejectedCase{"OffPlaneRegionZ", [] { return wedge(PlaneNormal::Z); },
                                   PlaneNormal::Z, "outer"},
                      // "mirror" lies on x = 0, so it is off the planes y = 0 and z = 0.
                      RejectedCase{"WrongNormalY", [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::Y, "mirror"},
                      RejectedCase{"WrongNormalZ", [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::Z, "mirror"},
                      // The mirror image would overlap the mesh.
                      RejectedCase{"BothSidesX", [] { return straddling(PlaneNormal::X); },
                                   PlaneNormal::X, "mirror"},
                      RejectedCase{"BothSidesY", [] { return straddling(PlaneNormal::Y); },
                                   PlaneNormal::Y, "mirror"},
                      RejectedCase{"BothSidesZ", [] { return straddling(PlaneNormal::Z); },
                                   PlaneNormal::Z, "mirror"},
                      // Its mirror would be a second node at the same place.
                      RejectedCase{"StrayPlaneNode", wedgeWithAStrayPlaneNode, PlaneNormal::X,
                                   "mirror"},
                      // A misspelt name would otherwise be ignored, leaving the mirror in the
                      // original region.
                      RejectedCase{"RenamedRegionMissing",
                                   [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::X,
                                   "mirror",
                                   {{"nowhere", "nowhere-mirror"}}},
                      // Region names must be unique, among the old and the new.
                      RejectedCase{"MirrorNameTaken",
                                   [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::X,
                                   "mirror",
                                   {{"outer", "solid-a"}}},
                      RejectedCase{"MirrorNameTwice",
                                   [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::X,
                                   "mirror",
                                   {{"outer", "copy"}, {"solid-b", "copy"}}},
                      // The plane region is removed, so its mirror would have no elements.
                      RejectedCase{"PlaneRegionRenamed",
                                   [] { return wedge(PlaneNormal::X); },
                                   PlaneNormal::X,
                                   "mirror",
                                   {{"mirror", "mirror-copy"}}}),
    [](const ::testing::TestParamInfo<RejectedCase> &testCase) {
      return std::string(testCase.param.name);
    });

} // namespace
