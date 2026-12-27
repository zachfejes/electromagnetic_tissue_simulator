#include "ets/physics/Tensor3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>

namespace ets {

namespace {

// The relative tolerance of the symmetry and semidefiniteness checks (D-120, D-121).
constexpr double RELATIVE_TOLERANCE = 1e-12;

bool allFinite(const std::array<double, 9> &components) {
  return std::ranges::all_of(components, [](double component) { return std::isfinite(component); });
}

} // namespace

Tensor3 Tensor3::isotropic(double value) noexcept {
  return Tensor3{{value, 0.0, 0.0, 0.0, value, 0.0, 0.0, 0.0, value}};
}

bool Tensor3::isSymmetric() const noexcept {
  const auto &t = components;
  if (!allFinite(t)) {
    return false;
  }
  const double largest =
      std::ranges::max(t, {}, [](double component) { return std::abs(component); });
  const double tolerance = RELATIVE_TOLERANCE * std::abs(largest);
  return std::abs(t[1] - t[3]) <= tolerance && std::abs(t[2] - t[6]) <= tolerance &&
         std::abs(t[5] - t[7]) <= tolerance;
}

Tensor3 Tensor3::symmetricPart() const noexcept {
  Tensor3 result{};
  for (std::size_t i = 0; i < 3; ++i) {
    for (std::size_t j = 0; j < 3; ++j) {
      result.components.at((3 * i) + j) =
          0.5 * (components.at((3 * i) + j) + components.at((3 * j) + i));
    }
  }
  return result;
}

std::array<double, 3> Tensor3::symmetricPartEigenvalues() const noexcept {
  // Cyclic Jacobi iteration (Golub & Van Loan, section 8.5 [from memory]): each rotation zeroes one
  // off-diagonal pair of the symmetric part, and the off-diagonal norm falls quadratically.
  // The result is accurate to about machine precision times the largest eigenvalue, even when
  // eigenvalues repeat (D-121).
  std::array<double, 9> a = symmetricPart().components;
  const auto at = [&a](std::size_t row, std::size_t col) -> double & {
    return a.at((3 * row) + col);
  };
  const auto offDiagonalSquares = [&a] { return (a[1] * a[1]) + (a[2] * a[2]) + (a[5] * a[5]); };
  const double frobeniusSquared = std::inner_product(a.begin(), a.end(), a.begin(), 0.0);
  const double epsilon = std::numeric_limits<double>::epsilon();
  const double threshold = epsilon * epsilon * frobeniusSquared;
  constexpr std::array<std::array<std::size_t, 2>, 3> PAIRS{{{0, 1}, {0, 2}, {1, 2}}};

  while (offDiagonalSquares() > threshold) {
    for (const auto &[p, q] : PAIRS) {
      const double apq = at(p, q);
      if (apq == 0.0) {
        continue;
      }
      // Rotation angle from cot(2 theta) = (a_qq - a_pp) / (2 a_pq); t = tan(theta), the
      // smaller root, computed without overflow.
      const double cot2 = (at(q, q) - at(p, p)) / (2.0 * apq);
      const double t = std::copysign(1.0, cot2) / (std::abs(cot2) + std::hypot(cot2, 1.0));
      const double c = 1.0 / std::hypot(t, 1.0);
      const double s = t * c;
      at(p, p) -= t * apq;
      at(q, q) += t * apq;
      at(p, q) = 0.0;
      at(q, p) = 0.0;
      const std::size_t r = 3 - p - q;
      const double arp = at(r, p);
      const double arq = at(r, q);
      at(r, p) = at(p, r) = (c * arp) - (s * arq);
      at(r, q) = at(q, r) = (s * arp) + (c * arq);
    }
  }

  std::array<double, 3> eigenvalues{a[0], a[4], a[8]};
  std::ranges::sort(eigenvalues);
  return eigenvalues;
}

bool Tensor3::isPositiveDefinite() const noexcept {
  return allFinite(components) && symmetricPartEigenvalues()[0] > 0.0;
}

bool Tensor3::isPositiveSemidefinite() const noexcept {
  if (!allFinite(components)) {
    return false;
  }
  const std::array<double, 3> eigenvalues = symmetricPartEigenvalues();
  // D-121 scales the tolerance by the largest |eigenvalue|. Using |lambda_3| alone gives the
  // same answer: if |lambda_1| is the larger, lambda_1 is negative and fails either way.
  return eigenvalues[0] >= -RELATIVE_TOLERANCE * std::abs(eigenvalues[2]);
}

} // namespace ets
