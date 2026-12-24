#include "ConvergenceCriteria.hpp"

#include "BenchmarkErrors.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace ets::test {

std::vector<double> observedOrders(std::span<const double> errors, std::span<const double> sizes) {
  if (errors.size() != sizes.size()) {
    throw std::invalid_argument("observedOrders: " + std::to_string(errors.size()) +
                                " errors but " + std::to_string(sizes.size()) +
                                " sizes; give one of each per mesh");
  }
  if (errors.size() < 2) {
    throw std::invalid_argument("observedOrders: an order needs at least two meshes, not " +
                                std::to_string(errors.size()));
  }
  std::vector<double> orders;
  for (std::size_t fine = 1; fine < errors.size(); ++fine) {
    orders.push_back(observedOrder(errors[fine - 1], errors[fine], sizes[fine - 1], sizes[fine]));
  }
  return orders;
}

double largestDrop(std::span<const double> orders) {
  double drop = 0.0;
  for (std::size_t next = 1; next < orders.size(); ++next) {
    drop = std::max(drop, orders[next - 1] - orders[next]);
  }
  return drop;
}

} // namespace ets::test
