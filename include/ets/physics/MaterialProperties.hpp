#pragma once

/// @file
/// @brief The properties of one material at one frequency and temperature.

#include "ets/physics/Tensor3.hpp"

namespace ets {

/// @brief The properties of one material at one frequency and temperature (D-119).
///
/// Relative properties are stored as given; the accessors give absolute values.
struct MaterialProperties {
  Tensor3 conductivity;         ///< Conductivity @f$ \sigma @f$, in S/m.
  Tensor3 relativePermittivity; ///< Relative permittivity @f$ \varepsilon_r @f$ (dimensionless).
  Tensor3 relativePermeability; ///< Relative permeability @f$ \mu_r @f$ (dimensionless).

  /// @brief The absolute permittivity, @f$ \varepsilon = \varepsilon_0 \varepsilon_r @f$.
  /// @return The permittivity, in F/m, with @f$ \varepsilon_0 @f$ = `VACUUM_PERMITTIVITY`.
  [[nodiscard]] Tensor3 permittivity() const noexcept;

  /// @brief The absolute permeability, @f$ \mu = \mu_0 \mu_r @f$.
  /// @return The permeability, in H/m, with @f$ \mu_0 @f$ = `VACUUM_PERMEABILITY`.
  [[nodiscard]] Tensor3 permeability() const noexcept;
};

} // namespace ets
