#pragma once

// The refinement studies' convergence criteria (D-164): the observed order between each pair of
// successive meshes, and how far the orders dip from one pair to the next. Test-only: a study
// needs an exact solution to have errors to take orders of.

#include <span>
#include <vector>

namespace ets::test {

/// The observed orders between successive meshes of a refinement study, coarsest pair first:
/// @f[ p_k = \frac{\ln(e_{k-1}/e_k)}{\ln(h_{k-1}/h_k)}, \quad k = 1, \dots, n-1, @f]
/// with @f$ e_k @f$ the error on mesh @f$ k @f$ and @f$ h_k @f$ its mean element size.
///
/// @param errors The error on each mesh, coarsest first, in any unit shared by all of them.
/// @param sizes The mean element size of each mesh, in the same order, in m (any length unit
///   shared by all of them gives the same orders).
/// @return The @f$ n-1 @f$ observed orders, dimensionless.
/// @throws std::invalid_argument If there are fewer than two meshes, or not one size per error.
std::vector<double> observedOrders(std::span<const double> errors, std::span<const double> sizes);

/// The largest fall from one observed order to the next,
/// @f$ \max(0, \max_k (p_{k-1} - p_k)) @f$: zero when the orders never fall. D-164 allows at
/// most 0.03.
///
/// @param orders Observed orders, coarsest pair first, as observedOrders returns them.
/// @return The largest fall, dimensionless; zero for fewer than two orders.
double largestDrop(std::span<const double> orders);

} // namespace ets::test
