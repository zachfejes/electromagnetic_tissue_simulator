#include "MeshReflection.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <cstddef>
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
  const RegionIndex plane = mesh.findRegion(planeRegion).value();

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

  // A reflection reverses orientation, so two corners of each mirrored tetrahedron are swapped
  // to keep it upright.
  std::vector<Tetrahedron> tetrahedra(mesh.tetrahedra().begin(), mesh.tetrahedra().end());
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    const auto &corners = tetrahedron.nodes;
    tetrahedra.push_back(Tetrahedron{{mirror.at(corners[0]), mirror.at(corners[2]),
                                      mirror.at(corners[1]), mirror.at(corners[3])},
                                     tetrahedron.region});
  }

  return {std::move(nodes), std::move(tetrahedra),
          std::vector<Triangle>(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end()),
          std::vector<Region>(mesh.regions().begin(), mesh.regions().end())};
}

} // namespace ets::test
