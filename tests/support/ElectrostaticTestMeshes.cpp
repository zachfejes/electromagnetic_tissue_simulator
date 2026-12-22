#include "ElectrostaticTestMeshes.hpp"

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/Tensor3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ets::test {

// The mesh made by `spec` with only the faces in `faces` (of xmin … zmax) kept as surface regions.
// The other faces are dropped, so nothing is imposed on them (D-63) and they act as natural
// boundaries, D · n = 0.
TetrahedralMesh boxWithFaces(const BoxMeshSpec &spec, const std::vector<std::string> &faces) {
  const TetrahedralMesh box = ets::generateBoxMesh(spec);
  std::vector<Region> regions;
  std::map<RegionIndex, RegionIndex> newIndex;
  for (std::size_t old = 0; old < box.regions().size(); ++old) {
    const Region &region = box.regions()[old];
    if (region.kind == RegionKind::Volume || std::ranges::find(faces, region.name) != faces.end()) {
      newIndex[static_cast<RegionIndex>(old)] = static_cast<RegionIndex>(regions.size());
      regions.push_back(region);
    }
  }
  std::vector<ets::Tetrahedron> tetrahedra(box.tetrahedra().begin(), box.tetrahedra().end());
  for (ets::Tetrahedron &tetrahedron : tetrahedra) {
    tetrahedron.region = newIndex.at(tetrahedron.region);
  }
  std::vector<Triangle> triangles;
  for (const Triangle &triangle : box.boundaryTriangles()) {
    if (newIndex.contains(triangle.region)) {
      triangles.push_back({.nodes = triangle.nodes, .region = newIndex.at(triangle.region)});
    }
  }
  return {std::vector<Vector3>(box.nodes().begin(), box.nodes().end()), std::move(tetrahedra),
          std::move(triangles), std::move(regions)};
}

// The mesh made by `spec` with only its zmin and zmax faces kept: plates on the box's bottom and
// top, with natural side faces. A potential that varies only along the box's z axis then satisfies
// every boundary condition with constant-voltage plates.
TetrahedralMesh plateMesh(const BoxMeshSpec &spec) { return boxWithFaces(spec, {"zmin", "zmax"}); }

// The rotation by `angle` (rad) about the unit vector `k`, by Rodrigues' formula
// R = I + sin θ [k]× + (1 − cos θ) [k]×², written out entry by entry.
Matrix3 rotation(const Vector3 &k, double angle) {
  const double s = std::sin(angle);
  const double c = 1.0 - std::cos(angle);
  return {{{1.0 - c * (k.y * k.y + k.z * k.z), -s * k.z + c * k.x * k.y, s * k.y + c * k.x * k.z},
           {s * k.z + c * k.x * k.y, 1.0 - c * (k.x * k.x + k.z * k.z), -s * k.x + c * k.y * k.z},
           {-s * k.y + c * k.x * k.z, s * k.x + c * k.y * k.z, 1.0 - c * (k.x * k.x + k.y * k.y)}}};
}

// R diag(d) Rᵀ, row by row: a symmetric tensor whose principal axes are the columns of R, with
// principal values d.
Tensor3 rotatedDiagonal(const Matrix3 &r, const std::array<double, 3> &d) {
  Tensor3 result{};
  for (std::size_t i = 0; i < 3; ++i) {
    for (std::size_t j = 0; j < 3; ++j) {
      double sum = 0.0;
      for (std::size_t m = 0; m < 3; ++m) {
        sum += r.at(i).at(m) * d.at(m) * r.at(j).at(m);
      }
      result.components.at((3 * i) + j) = sum;
    }
  }
  return result;
}

// A material with relative permittivity `permittivity`; σ and μᵣ play no part in electrostatics.
Material dielectric(const std::string &name, const Tensor3 &permittivity) {
  return {name, PropertyModel::constant(Tensor3::isotropic(0.0)),
          PropertyModel::constant(permittivity), PropertyModel::constant(Tensor3::isotropic(1.0))};
}

// The whole tilted, perturbed slab of tiltedSlab (but node perturbation seed 5) with all six of
// its faces kept as surface regions, xmin … zmax: plates zmin and zmax and four side faces.
TetrahedralMesh tiltedBox() {
  return ets::generateBoxMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.003, .cells = 4}},
      .crossSectionSize = {0.004, 0.005},
      .crossSectionCells = {3, 3},
      .transform = ets::BoxTransform{.rotationAxis = TILT_AXIS,
                                     .rotationAngle = TILT_ANGLE,
                                     .translation = TILT_SHIFT},
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 5},
  });
}

// `mesh` with its surface region `surface` replaced by two: `left`, the triangles whose centroid
// has x below `x` (m), and `right`, the others. They share the nodes along the dividing line.
TetrahedralMesh withSplitSurface(const TetrahedralMesh &mesh, const std::string &surface, double x,
                                 const std::string &left, const std::string &right) {
  std::vector<Region> regions(mesh.regions().begin(), mesh.regions().end());
  const auto split = static_cast<RegionIndex>(std::ranges::find(regions, surface, &Region::name) -
                                              regions.begin());
  regions[split].name = left;
  const auto rightIndex = static_cast<RegionIndex>(regions.size());
  regions.push_back({.name = right, .kind = RegionKind::Surface, .gmshTag = std::nullopt});
  std::vector<Triangle> triangles(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end());
  for (Triangle &triangle : triangles) {
    double centroid = 0.0;
    for (const ets::NodeIndex node : triangle.nodes) {
      centroid += mesh.nodes()[node].x / 3.0;
    }
    if (triangle.region == split && centroid >= x) {
      triangle.region = rightIndex;
    }
  }
  return {std::vector<Vector3>(mesh.nodes().begin(), mesh.nodes().end()),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::move(triangles), std::move(regions)};
}

// `mesh` with every node rotated by `r` about the origin.
TetrahedralMesh rotatedMesh(const TetrahedralMesh &mesh, const Matrix3 &r) {
  std::vector<Vector3> nodes;
  for (const Vector3 &p : mesh.nodes()) {
    nodes.push_back({(r[0][0] * p.x) + (r[0][1] * p.y) + (r[0][2] * p.z),
                     (r[1][0] * p.x) + (r[1][1] * p.y) + (r[1][2] * p.z),
                     (r[2][0] * p.x) + (r[2][1] * p.y) + (r[2][2] * p.z)});
  }
  return {std::move(nodes),
          std::vector<ets::Tetrahedron>(mesh.tetrahedra().begin(), mesh.tetrahedra().end()),
          std::vector<Triangle>(mesh.boundaryTriangles().begin(), mesh.boundaryTriangles().end()),
          std::vector<Region>(mesh.regions().begin(), mesh.regions().end())};
}

} // namespace ets::test
