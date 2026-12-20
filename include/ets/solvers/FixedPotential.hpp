#pragma once

/// @file
/// @brief The surface condition that holds a surface at a given potential.

namespace ets {

/// @brief Holds every node of a surface region at one potential (D-140).
///
/// A terminal of an electrostatic solve, or a grounded surface at 0 V. The surface's nodes are
/// removed from the unknowns of the linear system and their potential is moved to its right-hand
/// side (a Dirichlet condition).
struct FixedPotential {
  double voltage; ///< Potential of the surface, in V; finite.
};

} // namespace ets
