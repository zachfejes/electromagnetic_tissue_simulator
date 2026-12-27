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

// A quadrature point on a tetrahedron: its barycentric coordinates and its weight as a fraction
// of the tetrahedron's volume.
struct QuadraturePoint {
  std::array<double, 4> barycentric;
  double weight;
};

double factorial(int value) {
  double result = 1.0;
  for (int factor = 2; factor <= value; ++factor) {
    result *= factor;
  }
  return result;
}

// The degree-5 Grundmann–Möller rule on a tetrahedron (A. Grundmann and H. M. Möller, "Invariant
// integration formulas for the n-simplex by combinatorial methods", SIAM J. Numer. Anal. 15
// (1978) 282–290 [from memory]), with n = 3, s = 2 and degree d = 2s + 1 = 5:
//
//   ∫_T f dV ≈ n! |T| Σ_{i=0}^{s} (−1)^i 2^(−2s) (d + n − 2i)^d / (i! (d + n − i)!)
//                       Σ_{|β| = s − i} f(λ_j = (2β_j + 1) / (d + n − 2i)),
//
// the inner sum over the multi-indices β ∈ ℕ⁴ with |β| = s − i. That is 10, 4 and 1 points for
// i = 0, 1, 2, with weights (as fractions of |T|) 32/105, −81/140 and 4/15, which sum to 1. It
// is exact for every polynomial of degree at most 5; BenchmarkErrorsTest checks degree 4.
std::vector<QuadraturePoint> grundmannMoller5() {
  constexpr int DIMENSION = 3;
  constexpr int HALF_DEGREE = 2;
  constexpr int DEGREE = (2 * HALF_DEGREE) + 1;
  std::vector<QuadraturePoint> points;
  for (int level = 0; level <= HALF_DEGREE; ++level) {
    const int denominator = DEGREE + DIMENSION - (2 * level);
    const double sign = level % 2 == 0 ? 1.0 : -1.0;
    const double weight = factorial(DIMENSION) * sign * std::pow(2.0, -2 * HALF_DEGREE) *
                          std::pow(denominator, DEGREE) /
                          (factorial(level) * factorial(DEGREE + DIMENSION - level));
    const int order = HALF_DEGREE - level;
    for (int b0 = 0; b0 <= order; ++b0) {
      for (int b1 = 0; b0 + b1 <= order; ++b1) {
        for (int b2 = 0; b0 + b1 + b2 <= order; ++b2) {
          const int b3 = order - b0 - b1 - b2;
          points.push_back({{(2.0 * b0 + 1.0) / denominator, (2.0 * b1 + 1.0) / denominator,
                             (2.0 * b2 + 1.0) / denominator, (2.0 * b3 + 1.0) / denominator},
                            weight});
        }
      }
    }
  }
  return points;
}

const std::vector<QuadraturePoint> &quadrature() {
  static const std::vector<QuadraturePoint> RULE = grundmannMoller5();
  return RULE;
}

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

Vector3 pointAt(const std::array<Vector3, 4> &corner, const std::array<double, 4> &lambda) {
  Vector3 point{0.0, 0.0, 0.0};
  for (std::size_t vertex = 0; vertex < corner.size(); ++vertex) {
    point.x += lambda.at(vertex) * corner.at(vertex).x;
    point.y += lambda.at(vertex) * corner.at(vertex).y;
    point.z += lambda.at(vertex) * corner.at(vertex).z;
  }
  return point;
}

double squaredLength(const Vector3 &vector) {
  return (vector.x * vector.x) + (vector.y * vector.y) + (vector.z * vector.z);
}

// ∫_Ω g dV, with g given at a tetrahedron's index, its corners and the quadrature point's
// barycentric coordinates and position.
template <typename Integrand>
double integrate(const TetrahedralMesh &mesh, const Integrand &integrand) {
  double total = 0.0;
  const auto tetrahedra = mesh.tetrahedra();
  for (std::size_t index = 0; index < tetrahedra.size(); ++index) {
    const std::array<Vector3, 4> corner = corners(mesh, tetrahedra[index]);
    double sum = 0.0;
    for (const QuadraturePoint &point : quadrature()) {
      sum += point.weight * integrand(index, point.barycentric, pointAt(corner, point.barycentric));
    }
    total += volume(corner) * sum;
  }
  return total;
}

void requireCount(std::size_t actual, std::size_t expected, const char *function,
                  const char *what) {
  if (actual != expected) {
    throw std::invalid_argument(std::string(function) + ": expected " + std::to_string(expected) +
                                " " + what + ", got " + std::to_string(actual));
  }
}

bool positiveFinite(double value) { return std::isfinite(value) && value > 0.0; }

} // namespace

double l2Norm(const TetrahedralMesh &mesh, const ScalarFunction &function) {
  return std::sqrt(
      integrate(mesh, [&](std::size_t, const std::array<double, 4> &, const Vector3 &point) {
        const double value = function(point);
        return value * value;
      }));
}

double l2Norm(const TetrahedralMesh &mesh, const VectorFunction &function) {
  return std::sqrt(
      integrate(mesh, [&](std::size_t, const std::array<double, 4> &, const Vector3 &point) {
        return squaredLength(function(point));
      }));
}

double potentialL2Error(const TetrahedralMesh &mesh, std::span<const double> nodalValues,
                        const ScalarFunction &exact) {
  requireCount(nodalValues.size(), mesh.nodes().size(), "potentialL2Error", "nodal values");
  const auto tetrahedra = mesh.tetrahedra();
  return std::sqrt(integrate(
      mesh, [&](std::size_t index, const std::array<double, 4> &lambda, const Vector3 &point) {
        double approximate = 0.0;
        for (std::size_t vertex = 0; vertex < lambda.size(); ++vertex) {
          approximate += lambda.at(vertex) * nodalValues[tetrahedra[index].nodes.at(vertex)];
        }
        const double difference = approximate - exact(point);
        return difference * difference;
      }));
}

double fieldL2Error(const TetrahedralMesh &mesh, std::span<const Vector3> elementValues,
                    const VectorFunction &exact) {
  requireCount(elementValues.size(), mesh.tetrahedra().size(), "fieldL2Error", "element values");
  return std::sqrt(
      integrate(mesh, [&](std::size_t index, const std::array<double, 4> &, const Vector3 &point) {
        const Vector3 value = exact(point);
        return squaredLength({elementValues[index].x - value.x, elementValues[index].y - value.y,
                              elementValues[index].z - value.z});
      }));
}

double maxNodalError(const TetrahedralMesh &mesh, std::span<const double> nodalValues,
                     const ScalarFunction &exact) {
  requireCount(nodalValues.size(), mesh.nodes().size(), "maxNodalError", "nodal values");
  double largest = 0.0;
  const auto nodes = mesh.nodes();
  for (std::size_t node = 0; node < nodes.size(); ++node) {
    largest = std::max(largest, std::abs(nodalValues[node] - exact(nodes[node])));
  }
  return largest;
}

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
