#include "LinearTetrahedron.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Tensor3.hpp"

#include <array>
#include <cstddef>

namespace ets::detail {

namespace {

Vector3 minus(const Vector3 &u, const Vector3 &v) { return {u.x - v.x, u.y - v.y, u.z - v.z}; }

double dot(const Vector3 &u, const Vector3 &v) { return (u.x * v.x) + (u.y * v.y) + (u.z * v.z); }

Vector3 cross(const Vector3 &u, const Vector3 &v) {
  return {(u.y * v.z) - (u.z * v.y), (u.z * v.x) - (u.x * v.z), (u.x * v.y) - (u.y * v.x)};
}

Vector3 scaled(const Vector3 &u, double factor) {
  return {u.x * factor, u.y * factor, u.z * factor};
}

} // namespace

LinearTetrahedron linearTetrahedron(const TetrahedralMesh &mesh, const Tetrahedron &tetrahedron) {
  std::array<Vector3, 4> corners{};
  for (std::size_t corner = 0; corner < 4; ++corner) {
    corners.at(corner) = mesh.nodes()[tetrahedron.nodes.at(corner)];
  }
  return linearTetrahedron(corners);
}

Vector3 times(const Tensor3 &k, const Vector3 &u) {
  const std::array<double, 9> &t = k.components;
  return {(t[0] * u.x) + (t[1] * u.y) + (t[2] * u.z), (t[3] * u.x) + (t[4] * u.y) + (t[5] * u.z),
          (t[6] * u.x) + (t[7] * u.y) + (t[8] * u.z)};
}

LinearTetrahedron linearTetrahedron(const std::array<Vector3, 4> &corners) {
  const Vector3 e1 = minus(corners[1], corners[0]);
  const Vector3 e2 = minus(corners[2], corners[0]);
  const Vector3 e3 = minus(corners[3], corners[0]);
  const Vector3 n1 = cross(e2, e3);
  const double sixVolume = dot(e1, n1);
  const Vector3 g1 = scaled(n1, 1.0 / sixVolume);
  const Vector3 g2 = scaled(cross(e3, e1), 1.0 / sixVolume);
  const Vector3 g3 = scaled(cross(e1, e2), 1.0 / sixVolume);
  const Vector3 g0{-(g1.x + g2.x + g3.x), -(g1.y + g2.y + g3.y), -(g1.z + g2.z + g3.z)};
  return {.volume = sixVolume / 6.0, .gradients = {g0, g1, g2, g3}};
}

Vector3 gradient(const LinearTetrahedron &element, const std::array<double, 4> &values) {
  Vector3 sum{0.0, 0.0, 0.0};
  for (std::size_t corner = 0; corner < 4; ++corner) {
    const Vector3 term = scaled(element.gradients.at(corner), values.at(corner));
    sum = {sum.x + term.x, sum.y + term.y, sum.z + term.z};
  }
  return sum;
}

ElementMatrix stiffnessMatrix(const LinearTetrahedron &element, const Tensor3 &coefficient) {
  ElementMatrix matrix{};
  for (std::size_t j = 0; j < 4; ++j) {
    const Vector3 flux = times(coefficient, element.gradients.at(j));
    for (std::size_t i = 0; i < 4; ++i) {
      matrix.at(i).at(j) = element.volume * dot(element.gradients.at(i), flux);
    }
  }
  return matrix;
}

} // namespace ets::detail
