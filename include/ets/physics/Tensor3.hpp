#pragma once

/// @file
/// @brief A general 3 x 3 tensor for material properties.

#include <array>

namespace ets {

/// @brief A general (not necessarily symmetric) 3 x 3 tensor, the type of every material
/// property (D-120).
///
/// A property tensor maps a field to the material's response, for example Ohm's law
/// @f$ \mathbf{J} = \sigma \mathbf{E} @f$: @f$ \sigma_{ij} @f$ is the current density along
/// axis @f$ i @f$ produced by a unit field along axis @f$ j @f$. Components are in the global
/// mesh frame (D-122) and carry the unit of the property they hold (S/m for conductivity;
/// dimensionless for relative permittivity and permeability).
///
/// Passive, unbiased materials give symmetric tensors. A Hall term adds an antisymmetric part
/// @f$ \tfrac{1}{2}(T - T^{\mathsf T}) @f$, which pushes current perpendicular to the field and
/// does no work: the dissipated power density @f$ \mathbf{E} \cdot \sigma \mathbf{E} @f$ depends
/// only on the symmetric part. So passivity is judged on the symmetric part (D-121).
///
/// The struct holds any numbers; the checks below report on them, and materials use them to
/// reject invalid properties (D-121).
struct Tensor3 {
  /// Components in row-major order: `components[3 * i + j]` is @f$ T_{ij} @f$.
  std::array<double, 9> components;

  /// @brief An isotropic tensor, @f$ v I @f$.
  /// @param value The value @f$ v @f$ on the diagonal, in the unit of the property.
  /// @return The tensor with `value` on the diagonal and zero elsewhere.
  static Tensor3 isotropic(double value) noexcept;

  /// @brief Whether the tensor is symmetric, within a relative tolerance (D-120).
  ///
  /// True when every component is finite and
  /// @f$ |T_{ij} - T_{ji}| \le 10^{-12} \max_{kl} |T_{kl}| @f$ for each off-diagonal pair. The
  /// tolerance keeps rounding in a computed tensor from making it count as non-symmetric; the
  /// zero tensor is symmetric.
  /// @return Whether the tensor is symmetric.
  [[nodiscard]] bool isSymmetric() const noexcept;

  /// @brief The symmetric part, @f$ \tfrac{1}{2}(T + T^{\mathsf T}) @f$.
  /// @return The symmetric part, in the same unit as the tensor.
  [[nodiscard]] Tensor3 symmetricPart() const noexcept;

  /// @brief The eigenvalues of the symmetric part, in ascending order.
  ///
  /// Computed by cyclic Jacobi iteration (Golub & Van Loan, *Matrix Computations*, section
  /// 8.5 [from memory]): each plane rotation @f$ J^{\mathsf T} S J @f$ zeroes one off-diagonal pair
  /// of the symmetric part @f$ S @f$, and sweeps repeat until the off-diagonal sum of squares is at
  /// most @f$ \varepsilon^2 \lVert S \rVert_F^2 @f$, with @f$ \varepsilon @f$ the machine
  /// epsilon. The eigenvalues are then accurate to a small multiple of
  /// @f$ \varepsilon \lVert S \rVert_F @f$, including repeated ones; a diagonal tensor gives its
  /// diagonal exactly (D-121). The values are meaningless if a component is not finite.
  /// @return The three eigenvalues, smallest first, in the unit of the tensor.
  [[nodiscard]] std::array<double, 3> symmetricPartEigenvalues() const noexcept;

  /// @brief Whether the symmetric part is positive definite (D-121).
  ///
  /// True when every component is finite and the smallest eigenvalue of the symmetric part is
  /// greater than zero. Relative permittivity and permeability must be positive definite: even
  /// vacuum has @f$ \varepsilon_r = \mu_r = I @f$.
  /// @return Whether the symmetric part is positive definite.
  [[nodiscard]] bool isPositiveDefinite() const noexcept;

  /// @brief Whether the symmetric part is positive semidefinite, within a tolerance (D-121).
  ///
  /// True when every component is finite and the eigenvalues @f$ \lambda_1 \le \lambda_2 \le
  /// \lambda_3 @f$ of the symmetric part satisfy
  /// @f$ \lambda_1 \ge -10^{-12} \max(|\lambda_1|, |\lambda_3|) @f$. Conductivity must be
  /// positive semidefinite: zero is allowed for insulators, and the tolerance keeps a rotated
  /// tensor with a zero eigenvalue from failing on rounding.
  /// @return Whether the symmetric part is positive semidefinite.
  [[nodiscard]] bool isPositiveSemidefinite() const noexcept;
};

} // namespace ets
