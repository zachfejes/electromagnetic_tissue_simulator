#include "MeshReflection.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ets::test {

namespace {

// The point's mirror image across the plane `normal` = 0.
Vector3 mirrored(PlaneNormal normal, Vector3 point) {
  switch (normal) {
  case PlaneNormal::X:
    point.x = -point.x;
    break;
  case PlaneNormal::Y:
    point.y = -point.y;
    break;
  case PlaneNormal::Z:
    point.z = -point.z;
    break;
  }
  return point;
}

} // namespace

TetrahedralMesh reflectAcrossPlane(const TetrahedralMesh &mesh, PlaneNormal normal,
                                   const std::string &planeRegion) {
  const std::optional<RegionIndex> found = mesh.findRegion(planeRegion);
  if (!found) {
    throw std::invalid_argument("reflectAcrossPlane: no region \"" + planeRegion +
                                "\" to mirror across");
  }
  const RegionIndex plane = *found;
  if (mesh.regions()[plane].kind != RegionKind::Surface) {
    throw std::invalid_argument("reflectAcrossPlane: region \"" + planeRegion +
                                "\" is a volume; the plane must be a surface region");
  }

  std::vector<bool> onPlane(mesh.nodes().size(), false);
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region == plane) {
      for (const NodeIndex node : triangle.nodes) {
        onPlane.at(node) = true;
      }
    }
  }

  // Each node's mirror: itself on the plane, otherwise a new node appended after the originals.
  std::vector<Vector3> nodes(mesh.nodes().begin(), mesh.nodes().end());
  std::vector<NodeIndex> mirror(mesh.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    if (onPlane.at(node)) {
      mirror.at(node) = static_cast<NodeIndex>(node);
    } else {
      mirror.at(node) = static_cast<NodeIndex>(nodes.size());
      nodes.push_back(mirrored(normal, mesh.nodes()[node]));
    }
  }

  // The plane region is dropped, since its triangles end up inside the mirrored mesh, so the
  // regions after it move down by one.
  const auto renumbered = [plane](RegionIndex region) {
    return region < plane ? region : region - 1;
  };
  std::vector<Region> regions;
  for (std::size_t region = 0; region < mesh.regions().size(); ++region) {
    if (region != plane) {
      regions.push_back(mesh.regions()[region]);
    }
  }

  // A reflection reverses orientation, so two corners of each mirrored tetrahedron are swapped
  // to keep it upright.
  std::vector<Tetrahedron> tetrahedra;
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    tetrahedra.push_back(Tetrahedron{tetrahedron.nodes, renumbered(tetrahedron.region)});
  }
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    const auto &corners = tetrahedron.nodes;
    tetrahedra.push_back(Tetrahedron{{mirror.at(corners[0]), mirror.at(corners[2]),
                                      mirror.at(corners[1]), mirror.at(corners[3])},
                                     renumbered(tetrahedron.region)});
  }

  std::vector<Triangle> triangles;
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region != plane) {
      triangles.push_back(Triangle{triangle.nodes, renumbered(triangle.region)});
    }
  }
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region != plane) {
      const auto &corners = triangle.nodes;
      triangles.push_back(
          Triangle{{mirror.at(corners[0]), mirror.at(corners[2]), mirror.at(corners[1])},
                   renumbered(triangle.region)});
    }
  }

  return {std::move(nodes), std::move(tetrahedra), std::move(triangles), std::move(regions)};
}

} // namespace ets::test
