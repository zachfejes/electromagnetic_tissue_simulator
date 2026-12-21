#pragma once

/// @file
/// @brief The condition a solver applies to a surface region.

#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"

#include <variant>

namespace ets {

/// @brief The condition a solver applies to one surface region, chosen by the caller (D-138,
/// D-140).
///
/// `FixedPotential` holds a surface at a voltage; `Natural` imposes nothing. An open set of types:
/// later solvers add their own alternatives, such as an applied current.
using SurfaceCondition = std::variant<FixedPotential, Natural>;

} // namespace ets
