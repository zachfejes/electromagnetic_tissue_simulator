#include "BenchmarkErrors.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace ets::test {

namespace {

std::array<Vector3, 4> corners(const TetrahedralMesh &mesh, const Tetrahedron &tetrahedron) {
  const auto nodes = mesh.nodes();
  return {nodes[tetrahedron.nodes[0]], nodes[tetrahedron.nodes[1]], nodes[tetrahedron.nodes[2]],
          nodes[tetrahedron.nodes[3]]};
}

// |T| = det[b − a, c − a, d − a] / 6; positive, because mesh tetrahedra are positively oriented
// (D-78).
double volume(const std::array<Vector3, 4> &corner) {
  const Vector3 u{corner[1].x - corner[0].x, corner[1].y - corner[0].y, corner[1].z - corner[0].z};
  const Vector3 v{corner[2].x - corner[0].x, corner[2].y - corner[0].y, corner[2].z - corner[0].z};
  const Vector3 w{corner[3].x - corner[0].x, corner[3].y - corner[0].y, corner[3].z - corner[0].z};
  return ((u.x * ((v.y * w.z) - (v.z * w.y))) - (u.y * ((v.x * w.z) - (v.z * w.x))) +
          (u.z * ((v.x * w.y) - (v.y * w.x)))) /
         6.0;
}

bool positiveFinite(double value) { return std::isfinite(value) && value > 0.0; }

} // namespace

double meanElementSize(const TetrahedralMesh &mesh) {
  double total = 0.0;
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    total += volume(corners(mesh, tetrahedron));
  }
  return std::cbrt(total / static_cast<double>(mesh.tetrahedra().size()));
}

double observedOrder(double coarseError, double fineError, double coarseSize, double fineSize) {
  if (!positiveFinite(coarseError) || !positiveFinite(fineError) || !positiveFinite(coarseSize) ||
      !positiveFinite(fineSize) || coarseSize == fineSize) {
    throw std::invalid_argument("observedOrder: errors and sizes must be positive and finite, "
                                "and the sizes must differ");
  }
  return std::log(coarseError / fineError) / std::log(coarseSize / fineSize);
}

} // namespace ets::test
