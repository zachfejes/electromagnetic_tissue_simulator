#include "NestedRefinement.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ets::test {

namespace {

double signedVolume(const std::vector<Vector3> &nodes, const std::array<NodeIndex, 4> &corners) {
  const Vector3 &a = nodes[corners[0]];
  const Vector3 ab{nodes[corners[1]].x - a.x, nodes[corners[1]].y - a.y, nodes[corners[1]].z - a.z};
  const Vector3 ac{nodes[corners[2]].x - a.x, nodes[corners[2]].y - a.y, nodes[corners[2]].z - a.z};
  const Vector3 ad{nodes[corners[3]].x - a.x, nodes[corners[3]].y - a.y, nodes[corners[3]].z - a.z};
  return (ab.x * ((ac.y * ad.z) - (ac.z * ad.y))) + (ab.y * ((ac.z * ad.x) - (ac.x * ad.z))) +
         (ab.z * ((ac.x * ad.y) - (ac.y * ad.x)));
}

Vector3 midpoint(const Vector3 &a, const Vector3 &b) {
  return {(a.x + b.x) / 2.0, (a.y + b.y) / 2.0, (a.z + b.z) / 2.0};
}

double squaredDistance(const std::vector<Vector3> &nodes, const std::array<NodeIndex, 2> &ends) {
  const Vector3 &a = nodes[ends[0]];
  const Vector3 &b = nodes[ends[1]];
  return ((b.x - a.x) * (b.x - a.x)) + ((b.y - a.y) * (b.y - a.y)) + ((b.z - a.z) * (b.z - a.z));
}

// Appends the tetrahedron with these corners in `region`, swapping two corners if needed so it
// is positively oriented.
void addPositive(std::vector<Tetrahedron> &tetrahedra, const std::vector<Vector3> &nodes,
                 std::array<NodeIndex, 4> corners, RegionIndex region) {
  if (signedVolume(nodes, corners) < 0.0) {
    std::swap(corners[2], corners[3]);
  }
  tetrahedra.push_back({corners, region});
}

} // namespace

TetrahedralMesh refineNested(const TetrahedralMesh &mesh,
                             const std::map<std::string, SurfaceProjection> &projections) {
  // The projection of each region, by region index; null where there is none.
  std::vector<const SurfaceProjection *> projectionOf(mesh.regions().size(), nullptr);
  for (const auto &[name, projection] : projections) {
    const auto region = mesh.findRegion(name);
    if (!region) {
      throw std::invalid_argument("refineNested: no region \"" + name +
                                  "\" to project onto; the mesh has no region of that name");
    }
    if (mesh.regions()[*region].kind != RegionKind::Surface) {
      throw std::invalid_argument("refineNested: region \"" + name +
                                  "\" is a volume; only surface regions can be projected onto");
    }
    projectionOf[*region] = &projection;
  }
  std::vector<Vector3> nodes(mesh.nodes().begin(), mesh.nodes().end());
  std::vector<Tetrahedron> tetrahedra;
  // The node added on each edge, keyed by the edge's end nodes in ascending order, so the
  // tetrahedra around an edge share it.
  std::map<std::pair<NodeIndex, NodeIndex>, NodeIndex> edgeNodes;
  const auto edgeNode = [&](NodeIndex from, NodeIndex to) {
    const auto [entry, added] = edgeNodes.try_emplace(std::minmax(from, to), 0);
    if (added) {
      nodes.push_back(midpoint(nodes[from], nodes[to]));
      entry->second = static_cast<NodeIndex>(nodes.size() - 1);
    }
    return entry->second;
  };
  // The surface region that moved each projected new node.
  std::map<NodeIndex, RegionIndex> projectedBy;
  // Each boundary triangle becomes its three corner triangles and the middle one.
  std::vector<Triangle> triangles;
  for (const Triangle &parent : mesh.boundaryTriangles()) {
    const auto &corner = parent.nodes;
    const NodeIndex m01 = edgeNode(corner[0], corner[1]);
    const NodeIndex m02 = edgeNode(corner[0], corner[2]);
    const NodeIndex m12 = edgeNode(corner[1], corner[2]);
    // On a projected surface, the new nodes move from the edges' midpoints onto the surface.
    if (const SurfaceProjection *projection = projectionOf[parent.region]) {
      const auto project = [&](NodeIndex node, NodeIndex from, NodeIndex to) {
        const auto [entry, added] = projectedBy.try_emplace(node, parent.region);
        if (!added && entry->second != parent.region) {
          throw std::invalid_argument(
              "refineNested: the edge between nodes " + std::to_string(from) + " and " +
              std::to_string(to) + " lies on the projected surfaces \"" +
              mesh.regions()[entry->second].name + "\" and \"" +
              mesh.regions()[parent.region].name +
              "\", so its new node can't be placed on both; project only one of them");
        }
        nodes[node] = (*projection)(midpoint(nodes[from], nodes[to]));
      };
      project(m01, corner[0], corner[1]);
      project(m02, corner[0], corner[2]);
      project(m12, corner[1], corner[2]);
    }
    triangles.push_back({{corner[0], m01, m02}, parent.region});
    triangles.push_back({{m01, corner[1], m12}, parent.region});
    triangles.push_back({{m02, m12, corner[2]}, parent.region});
    triangles.push_back({{m01, m12, m02}, parent.region});
  }
  for (const Tetrahedron &parent : mesh.tetrahedra()) {
    const auto midpoint = [&](std::size_t first, std::size_t second) {
      return edgeNode(parent.nodes[first], parent.nodes[second]);
    };
    const NodeIndex m01 = midpoint(0, 1);
    const NodeIndex m02 = midpoint(0, 2);
    const NodeIndex m03 = midpoint(0, 3);
    const NodeIndex m12 = midpoint(1, 2);
    const NodeIndex m13 = midpoint(1, 3);
    const NodeIndex m23 = midpoint(2, 3);
    const auto &corner = parent.nodes;
    addPositive(tetrahedra, nodes, {corner[0], m01, m02, m03}, parent.region);
    addPositive(tetrahedra, nodes, {m01, corner[1], m12, m13}, parent.region);
    addPositive(tetrahedra, nodes, {m02, m12, corner[2], m23}, parent.region);
    addPositive(tetrahedra, nodes, {m03, m13, m23, corner[3]}, parent.region);
    // The inner octahedron has three diagonals, each joining the midpoints of two opposite
    // edges. It is cut into four tetrahedra around the shortest one; the ends of the other two
    // diagonals, taken alternately, form the ring around it.
    const std::array<std::array<NodeIndex, 2>, 3> diagonals{{{m01, m23}, {m02, m13}, {m03, m12}}};
    std::size_t shortest = 0;
    for (std::size_t candidate = 1; candidate < diagonals.size(); ++candidate) {
      if (squaredDistance(nodes, diagonals[candidate]) <
          squaredDistance(nodes, diagonals[shortest])) {
        shortest = candidate;
      }
    }
    const auto &firstOther = diagonals[(shortest + 1) % 3];
    const auto &secondOther = diagonals[(shortest + 2) % 3];
    const std::array<NodeIndex, 4> ring{firstOther[0], secondOther[0], firstOther[1],
                                        secondOther[1]};
    const auto &axis = diagonals[shortest];
    for (std::size_t step = 0; step < ring.size(); ++step) {
      addPositive(tetrahedra, nodes, {axis[0], axis[1], ring[step], ring[(step + 1) % ring.size()]},
                  parent.region);
    }
  }
  return {std::move(nodes), std::move(tetrahedra), std::move(triangles),
          std::vector<Region>(mesh.regions().begin(), mesh.regions().end())};
}

} // namespace ets::test
