#include "MeshReflection.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ets::test {

namespace {

// How far from the plane a node may be and still count as on it, relative to the mesh's largest
// coordinate: Gmsh writes nodes on a coordinate plane at about 1e-16 of the model's size, not at
// exactly 0, while a node that belongs off the plane is a sizeable fraction of it away.
constexpr double RELATIVE_PLANE_TOLERANCE = 1e-9;

// The point's coordinate along `normal`: its signed distance from the plane `normal` = 0.
double &coordinateAlong(PlaneNormal normal, Vector3 &point) {
  if (normal == PlaneNormal::X) {
    return point.x;
  }
  if (normal == PlaneNormal::Y) {
    return point.y;
  }
  return point.z;
}

double distanceFromPlane(PlaneNormal normal, Vector3 point) {
  return coordinateAlong(normal, point);
}

// The point's mirror image across the plane `normal` = 0.
Vector3 mirrored(PlaneNormal normal, Vector3 point) {
  double &coordinate = coordinateAlong(normal, point);
  coordinate = -coordinate;
  return point;
}

} // namespace

TetrahedralMesh reflectAcrossPlane(const TetrahedralMesh &mesh, PlaneNormal normal,
                                   const std::string &planeRegion,
                                   const std::map<std::string, std::string> &mirrorRegionNames) {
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

  std::set<std::string> newNames;
  for (const auto &[original, renamed] : mirrorRegionNames) {
    if (original == planeRegion) {
      throw std::invalid_argument(
          std::format("reflectAcrossPlane: the plane region \"{}\" is removed by the reflection, "
                      "so its mirror cannot be named \"{}\"",
                      original, renamed));
    }
    if (!mesh.findRegion(original)) {
      throw std::invalid_argument(
          std::format("reflectAcrossPlane: no region \"{}\" to give its mirror the name \"{}\"",
                      original, renamed));
    }
    if (mesh.findRegion(renamed) || !newNames.insert(renamed).second) {
      throw std::invalid_argument(
          std::format("reflectAcrossPlane: the mirror name \"{}\" for region \"{}\" is already "
                      "used; region names must be unique",
                      renamed, original));
    }
  }

  std::vector<bool> onPlane(mesh.nodes().size(), false);
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region == plane) {
      for (const NodeIndex node : triangle.nodes) {
        onPlane.at(node) = true;
      }
    }
  }

  double largestCoordinate = 0.0;
  for (const Vector3 &point : mesh.nodes()) {
    largestCoordinate =
        std::max({largestCoordinate, std::abs(point.x), std::abs(point.y), std::abs(point.z)});
  }
  const double tolerance = RELATIVE_PLANE_TOLERANCE * largestCoordinate;
  // The side of the plane the rest of the mesh lies on, set by the first node off the plane:
  // +1 or -1, and 0 until that node is seen.
  double side = 0.0;
  std::size_t firstOffPlane = 0;
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double distance = distanceFromPlane(normal, mesh.nodes()[node]);
    if (!onPlane.at(node)) {
      if (std::abs(distance) <= tolerance) {
        throw std::invalid_argument(std::format(
            "reflectAcrossPlane: node {} lies on the plane but on no triangle of region \"{}\"; "
            "its mirror would be a second node at the same place",
            node, planeRegion));
      }
      if (side * distance < 0.0) {
        throw std::invalid_argument(std::format(
            "reflectAcrossPlane: nodes {} and {} are on opposite sides of the plane; the mesh "
            "must lie on one side, or its mirror image would overlap it",
            firstOffPlane, node));
      }
      if (side == 0.0) {
        side = std::copysign(1.0, distance);
        firstOffPlane = node;
      }
    }
    if (onPlane.at(node) && std::abs(distance) > tolerance) {
      throw std::invalid_argument(
          std::format("reflectAcrossPlane: node {} of region \"{}\" is {} m from the plane, more "
                      "than the tolerance of {} m",
                      node, planeRegion, distance, tolerance));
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

  // Each region's region for mirrored elements: its own, renumbered, or a new region named by
  // mirrorRegionNames, added after the others.
  std::vector<RegionIndex> mirrorRegion(mesh.regions().size());
  for (std::size_t region = 0; region < mesh.regions().size(); ++region) {
    const auto renamed = mirrorRegionNames.find(mesh.regions()[region].name);
    if (renamed == mirrorRegionNames.end()) {
      mirrorRegion.at(region) = renumbered(static_cast<RegionIndex>(region));
    } else {
      mirrorRegion.at(region) = static_cast<RegionIndex>(regions.size());
      regions.push_back(Region{renamed->second, mesh.regions()[region].kind, {}});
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
                                     mirrorRegion.at(tetrahedron.region)});
  }

  std::vector<Triangle> triangles;
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region != plane) {
      triangles.push_back(Triangle{triangle.nodes, renumbered(triangle.region)});
    }
  }
  // The mesh gives a triangle's corner order no meaning, so a mirrored triangle keeps its order.
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    if (triangle.region != plane) {
      const auto &corners = triangle.nodes;
      triangles.push_back(
          Triangle{{mirror.at(corners[0]), mirror.at(corners[1]), mirror.at(corners[2])},
                   mirrorRegion.at(triangle.region)});
    }
  }

  return {std::move(nodes), std::move(tetrahedra), std::move(triangles), std::move(regions)};
}

} // namespace ets::test
