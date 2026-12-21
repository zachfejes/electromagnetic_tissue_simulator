#pragma once

/// @file
/// @brief The surface condition that imposes nothing.

namespace ets {

/// @brief Imposes nothing on a surface region (D-140).
///
/// In the weak form of an electrostatic solve, a surface whose nodes stay unknowns gets the
/// natural condition: zero normal displacement, @f$ \mathbf{D} \cdot \mathbf{n} = 0 @f$, on the
/// outer boundary, and continuity of @f$ \mathbf{D} \cdot \mathbf{n} @f$ across an interior
/// surface. A node that also lies on a `FixedPotential` surface takes that surface's voltage.
struct Natural {};

} // namespace ets
