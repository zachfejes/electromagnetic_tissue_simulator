#include "ets/physics/Tensor3.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace {

using ets::Tensor3;

TEST(Tensor3Construction, IsotropicHasTheValueOnTheDiagonalAndZeroElsewhere) {
  const Tensor3 tensor = Tensor3::isotropic(2.5);

  const std::array<double, 9> expected{2.5, 0.0, 0.0, 0.0, 2.5, 0.0, 0.0, 0.0, 2.5};
  EXPECT_EQ(tensor.components, expected);
}

// Rows of a tensor, for readability: row-major, as stored.
Tensor3 tensorFromRows(const std::array<double, 3> &row0, const std::array<double, 3> &row1,
                       const std::array<double, 3> &row2) {
  return Tensor3{{row0[0], row0[1], row0[2], row1[0], row1[1], row1[2], row2[0], row2[1], row2[2]}};
}

TEST(Tensor3Symmetry, SymmetricTensorIsSymmetric) {
  // The muscle example: fibres at 45 degrees in the xy-plane.
  const Tensor3 tensor = tensorFromRows({0.3, 0.2, 0.0}, {0.2, 0.3, 0.0}, {0.0, 0.0, 0.1});

  EXPECT_TRUE(tensor.isSymmetric());
}

TEST(Tensor3Symmetry, ZeroTensorIsSymmetric) {
  // The tolerance is zero here, so equal components must count as within it.
  EXPECT_TRUE(Tensor3::isotropic(0.0).isSymmetric());
}

TEST(Tensor3Symmetry, TensorWithAntisymmetricPartIsNotSymmetric) {
  // A Hall term adds +h to xy and -h to yx.
  const Tensor3 tensor = tensorFromRows({0.3, 0.25, 0.0}, {0.15, 0.3, 0.0}, {0.0, 0.0, 0.1});

  EXPECT_FALSE(tensor.isSymmetric());
}

// Differences below are powers of two, so they are exact in binary floating point.
// With the largest |component| 1, the tolerance is 1e-12; 2^-40 (about 9.1e-13) is inside it
// and 2^-39 (about 1.8e-12) is outside it.
TEST(Tensor3Symmetry, AsymmetryInAnyOffDiagonalPairIsDetected) {
  // An antisymmetric part on each pair in turn: xy, xz, yz.
  const std::array<Tensor3, 3> tensors{
      tensorFromRows({1.0, 0.5, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}),
      tensorFromRows({1.0, 0.0, 0.5}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}),
      tensorFromRows({1.0, 0.0, 0.0}, {0.0, 1.0, 0.5}, {0.0, 0.0, 1.0}),
  };

  for (std::size_t pair = 0; pair < tensors.size(); ++pair) {
    EXPECT_FALSE(tensors.at(pair).isSymmetric()) << "pair " << pair << " (xy, xz, yz)";
  }
}

TEST(Tensor3Symmetry, DifferenceWithinToleranceIsSymmetric) {
  const double xy = 0.5;
  const Tensor3 tensor =
      tensorFromRows({1.0, xy, 0.0}, {xy + std::ldexp(1.0, -40), 1.0, 0.0}, {0.0, 0.0, 1.0});

  EXPECT_TRUE(tensor.isSymmetric());
}

TEST(Tensor3Symmetry, DifferenceBeyondToleranceIsNotSymmetric) {
  const double xy = 0.5;
  const Tensor3 tensor =
      tensorFromRows({1.0, xy, 0.0}, {xy + std::ldexp(1.0, -39), 1.0, 0.0}, {0.0, 0.0, 1.0});

  EXPECT_FALSE(tensor.isSymmetric());
}

TEST(Tensor3Symmetry, ToleranceScalesWithTheLargestComponentMagnitude) {
  // The largest |component| is 2^20 (negative), so the tolerance is about 1.05e-6 and a
  // difference of 2^-21 (about 4.8e-7) is inside it; an absolute 1e-12 would reject it.
  const double big = -std::ldexp(1.0, 20);
  const Tensor3 tensor =
      tensorFromRows({big, 0.5, 0.0}, {0.5 + std::ldexp(1.0, -21), big, 0.0}, {0.0, 0.0, big});

  EXPECT_TRUE(tensor.isSymmetric());
}

TEST(Tensor3Symmetry, TensorWithNonFiniteComponentIsNotSymmetric) {
  constexpr double INF = std::numeric_limits<double>::infinity();
  constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();

  EXPECT_FALSE(Tensor3::isotropic(INF).isSymmetric());
  EXPECT_FALSE(Tensor3::isotropic(NOT_A_NUMBER).isSymmetric());
}

TEST(Tensor3SymmetricPart, AveragesEachOffDiagonalPairAndKeepsTheDiagonal) {
  const Tensor3 tensor = tensorFromRows({1.0, 0.75, -2.0}, {0.25, 3.0, 4.0}, {1.0, 5.0, -6.0});

  const Tensor3 expected = tensorFromRows({1.0, 0.5, -0.5}, {0.5, 3.0, 4.5}, {-0.5, 4.5, -6.0});
  EXPECT_EQ(tensor.symmetricPart().components, expected.components);
}

TEST(Tensor3Eigenvalues, DiagonalTensorGivesItsDiagonalInAscendingOrder) {
  const Tensor3 tensor = tensorFromRows({3.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 2.0});

  const std::array<double, 3> expected{1.0, 2.0, 3.0};
  EXPECT_EQ(tensor.symmetricPartEigenvalues(), expected);
}

// Expected eigenvalues are O(1); the closed form is accurate to a few ulps of the largest.
constexpr double EIGENVALUE_TOLERANCE = 1e-14;

TEST(Tensor3Eigenvalues, NonDiagonalTensorGivesItsEigenvaluesInAscendingOrder) {
  // The 1D Laplacian stencil: eigenvalues 2 - sqrt(2), 2 and 2 + sqrt(2).
  const Tensor3 tensor = tensorFromRows({2.0, -1.0, 0.0}, {-1.0, 2.0, -1.0}, {0.0, -1.0, 2.0});

  const std::array<double, 3> eigenvalues = tensor.symmetricPartEigenvalues();

  EXPECT_NEAR(eigenvalues[0], 2.0 - std::sqrt(2.0), EIGENVALUE_TOLERANCE);
  EXPECT_NEAR(eigenvalues[1], 2.0, EIGENVALUE_TOLERANCE);
  EXPECT_NEAR(eigenvalues[2], 2.0 + std::sqrt(2.0), EIGENVALUE_TOLERANCE);
}

TEST(Tensor3Eigenvalues, AntisymmetricPartDoesNotChangeTheEigenvalues) {
  // The Laplacian stencil plus a Hall-like term h = 0.75 on the xy pair: its symmetric part
  // is the stencil itself.
  const Tensor3 tensor = tensorFromRows({2.0, -0.25, 0.0}, {-1.75, 2.0, -1.0}, {0.0, -1.0, 2.0});

  const std::array<double, 3> eigenvalues = tensor.symmetricPartEigenvalues();

  EXPECT_NEAR(eigenvalues[0], 2.0 - std::sqrt(2.0), EIGENVALUE_TOLERANCE);
  EXPECT_NEAR(eigenvalues[1], 2.0, EIGENVALUE_TOLERANCE);
  EXPECT_NEAR(eigenvalues[2], 2.0 + std::sqrt(2.0), EIGENVALUE_TOLERANCE);
}

TEST(Tensor3Eigenvalues, RepeatedEigenvaluesAreFound) {
  // Two pairs of tensors, each with a repeated eigenvalue: the muscle example (fibres at 45
  // degrees: 0.1, 0.1, 0.5) and the all-ones-plus-identity matrix (1, 1, 4) and its negative.
  struct Case {
    Tensor3 tensor;
    std::array<double, 3> expected;
  };
  const std::array<Case, 3> cases{{
      {tensorFromRows({0.3, 0.2, 0.0}, {0.2, 0.3, 0.0}, {0.0, 0.0, 0.1}), {0.1, 0.1, 0.5}},
      {tensorFromRows({2.0, 1.0, 1.0}, {1.0, 2.0, 1.0}, {1.0, 1.0, 2.0}), {1.0, 1.0, 4.0}},
      {tensorFromRows({-2.0, -1.0, -1.0}, {-1.0, -2.0, -1.0}, {-1.0, -1.0, -2.0}),
       {-4.0, -1.0, -1.0}},
  }};

  for (const Case &testCase : cases) {
    const std::array<double, 3> eigenvalues = testCase.tensor.symmetricPartEigenvalues();
    for (std::size_t k = 0; k < 3; ++k) {
      EXPECT_NEAR(eigenvalues.at(k), testCase.expected.at(k), EIGENVALUE_TOLERANCE)
          << "eigenvalue " << k << " of case expecting " << testCase.expected.at(k);
    }
  }
}

TEST(Tensor3Eigenvalues, RankOneTensorHasTwoZeroEigenvaluesToMachinePrecision) {
  // n n^T for the unit vector n = (1, 2, 2) / 3: a conductor along n only, eigenvalues 0, 0, 1.
  // The zero eigenvalues must come out far inside the semidefinite tolerance (D-121).
  const double ninth = 1.0 / 9.0;
  const Tensor3 tensor =
      tensorFromRows({ninth, 2 * ninth, 2 * ninth}, {2 * ninth, 4 * ninth, 4 * ninth},
                     {2 * ninth, 4 * ninth, 4 * ninth});

  const std::array<double, 3> eigenvalues = tensor.symmetricPartEigenvalues();

  EXPECT_NEAR(eigenvalues[0], 0.0, EIGENVALUE_TOLERANCE);
  EXPECT_NEAR(eigenvalues[1], 0.0, EIGENVALUE_TOLERANCE);
  EXPECT_NEAR(eigenvalues[2], 1.0, EIGENVALUE_TOLERANCE);
}

TEST(Tensor3Definiteness, IdentityIsPositiveDefinite) {
  // Vacuum: relative permittivity and permeability are the identity.
  EXPECT_TRUE(Tensor3::isotropic(1.0).isPositiveDefinite());
}

// Symmetric, eigenvalues -0.4, 0.1 and 0.6: a field along (1, -1, 0) would gain energy.
Tensor3 indefiniteTensor() {
  return tensorFromRows({0.1, 0.5, 0.0}, {0.5, 0.1, 0.0}, {0.0, 0.0, 0.1});
}

TEST(Tensor3Definiteness, IndefiniteTensorIsNotPositiveDefinite) {
  EXPECT_FALSE(indefiniteTensor().isPositiveDefinite());
}

TEST(Tensor3Definiteness, NonFiniteTensorIsNotPositiveDefinite) {
  EXPECT_FALSE(Tensor3::isotropic(std::numeric_limits<double>::infinity()).isPositiveDefinite());
  EXPECT_FALSE(Tensor3::isotropic(std::numeric_limits<double>::quiet_NaN()).isPositiveDefinite());
}

TEST(Tensor3Definiteness, ZeroEigenvalueIsNotPositiveDefinite) {
  const Tensor3 tensor = tensorFromRows({1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 0.0});

  EXPECT_FALSE(tensor.isPositiveDefinite());
}

TEST(Tensor3Definiteness, TinyPositiveEigenvalueIsPositiveDefinite) {
  // No tolerance applies to definiteness: any positive eigenvalue counts.
  const Tensor3 tensor = tensorFromRows({1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1e-300});

  EXPECT_TRUE(tensor.isPositiveDefinite());
}

TEST(Tensor3Definiteness, OnlyTheSymmetricPartIsChecked) {
  // A large Hall term on the xy pair; the symmetric part is the identity.
  const Tensor3 tensor = tensorFromRows({1.0, 5.0, 0.0}, {-5.0, 1.0, 0.0}, {0.0, 0.0, 1.0});

  EXPECT_TRUE(tensor.isPositiveDefinite());
}

TEST(Tensor3Semidefiniteness, ZeroTensorIsPositiveSemidefinite) {
  // Vacuum and insulators: zero conductivity.
  EXPECT_TRUE(Tensor3::isotropic(0.0).isPositiveSemidefinite());
}

TEST(Tensor3Semidefiniteness, IndefiniteTensorIsNotPositiveSemidefinite) {
  EXPECT_FALSE(indefiniteTensor().isPositiveSemidefinite());
}

// With the largest |eigenvalue| 1, the tolerance is -1e-12; -2^-41 (about -4.5e-13) is inside
// it and -2^-39 (about -1.8e-12) is outside it.
TEST(Tensor3Semidefiniteness, NegativeEigenvalueWithinToleranceIsPositiveSemidefinite) {
  const Tensor3 tensor =
      tensorFromRows({1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, -std::ldexp(1.0, -41)});

  EXPECT_TRUE(tensor.isPositiveSemidefinite());
}

TEST(Tensor3Semidefiniteness, NegativeEigenvalueBeyondToleranceIsNotPositiveSemidefinite) {
  const Tensor3 tensor =
      tensorFromRows({1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, -std::ldexp(1.0, -39)});

  EXPECT_FALSE(tensor.isPositiveSemidefinite());
}

TEST(Tensor3Semidefiniteness, ToleranceScalesWithTheLargestEigenvalueMagnitude) {
  // The largest |eigenvalue| is 2^20, so the tolerance is about -1.05e-6 and -2^-21 (about
  // -4.8e-7) is inside it; an absolute -1e-12 would reject it.
  const double big = std::ldexp(1.0, 20);
  const Tensor3 tensor =
      tensorFromRows({big, 0.0, 0.0}, {0.0, big, 0.0}, {0.0, 0.0, -std::ldexp(1.0, -21)});

  EXPECT_TRUE(tensor.isPositiveSemidefinite());
}

TEST(Tensor3Semidefiniteness, NonFiniteTensorIsNotPositiveSemidefinite) {
  EXPECT_FALSE(
      Tensor3::isotropic(std::numeric_limits<double>::infinity()).isPositiveSemidefinite());
  EXPECT_FALSE(
      Tensor3::isotropic(std::numeric_limits<double>::quiet_NaN()).isPositiveSemidefinite());
}

TEST(Tensor3Semidefiniteness, RotatedRankOneTensorIsPositiveSemidefinite) {
  // A conductor along n = (1, 2, 2) / 3 only: two zero eigenvalues that rounding must not
  // push below the tolerance.
  const double ninth = 1.0 / 9.0;
  const Tensor3 tensor =
      tensorFromRows({ninth, 2 * ninth, 2 * ninth}, {2 * ninth, 4 * ninth, 4 * ninth},
                     {2 * ninth, 4 * ninth, 4 * ninth});

  EXPECT_TRUE(tensor.isPositiveSemidefinite());
}

} // namespace
