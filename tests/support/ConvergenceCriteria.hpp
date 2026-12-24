#pragma once

// The refinement studies' convergence criteria (D-164): the observed order between each pair of
// successive meshes, and how much the orders dip from one pair to the next.

#include <span>
#include <vector>

namespace ets::test {

/// The observed orders between successive meshes of a refinement study.
std::vector<double> observedOrders(std::span<const double> errors, std::span<const double> sizes);

/// The largest fall from one observed order to the next.
double largestDrop(std::span<const double> orders);

} // namespace ets::test
