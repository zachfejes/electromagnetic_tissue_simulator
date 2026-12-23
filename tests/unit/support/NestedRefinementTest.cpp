// Careful nesting (D-163): uniform refinement that keeps every node and places new surface nodes
// on the exact surfaces. Checked on hand-built meshes whose refined nodes can be written out.

#include "NestedRefinement.hpp"

#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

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

// Two tetrahedra sharing the face (1, 2, 3): "lower" (0, 1, 2, 3) and "upper" (1, 2, 3, 4), both
// positively oriented, with 5 nodes and 9 edges.
TetrahedralMesh twoTetrahedra() {
  return {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}},
          {{{0, 1, 2, 3}, 0}, {{1, 2, 3, 4}, 1}},
          {},
          {{"lower", RegionKind::Volume, {}}, {"upper", RegionKind::Volume, {}}}};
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

} // namespace
