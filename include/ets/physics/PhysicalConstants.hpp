#pragma once

/// @file
/// @brief Physical constants used by the material model.

namespace ets {

/// Vacuum permittivity @f$ \varepsilon_0 @f$, in F/m (CODATA 2022 [from memory]; D-119).
inline constexpr double VACUUM_PERMITTIVITY = 8.8541878188e-12;

/// Vacuum permeability @f$ \mu_0 @f$, in H/m (CODATA 2022 [from memory]; D-119).
inline constexpr double VACUUM_PERMEABILITY = 1.25663706127e-6;

} // namespace ets
