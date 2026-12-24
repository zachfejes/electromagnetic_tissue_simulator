#include "ConvergenceCriteria.hpp"

#include "BenchmarkErrors.hpp"

#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>

namespace ets::test {

std::vector<double> observedOrders(std::span<const double> errors, std::span<const double> sizes) {
  std::vector<double> orders;
  for (std::size_t fine = 1; fine < errors.size(); ++fine) {
    orders.push_back(observedOrder(errors[fine - 1], errors[fine], sizes[fine - 1], sizes[fine]));
  }
  return orders;
}

double largestDrop(std::span<const double> /*orders*/) {
  throw std::logic_error("Not implemented: largestDrop");
}

} // namespace ets::test
