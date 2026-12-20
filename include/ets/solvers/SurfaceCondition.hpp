#pragma once

/// @file
/// @brief The condition a solver applies to a surface region.

#include "ets/solvers/FixedPotential.hpp"

#include <variant>

namespace ets {

/// @brief The condition a solver applies to one surface region, chosen by the caller (D-138,
/// D-140).
///
/// An open set of types: later solvers add their own alternatives, such as an applied current.
using SurfaceCondition = std::variant<FixedPotential>;

} // namespace ets
