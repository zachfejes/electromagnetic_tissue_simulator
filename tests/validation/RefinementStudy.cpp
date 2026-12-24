#include "RefinementStudy.hpp"

#include "ConvergenceCriteria.hpp"
#include "NestedRefinement.hpp"

#include "ets/core/TetrahedralMesh.hpp"

#include <array>
#include <functional>
#include <iostream>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ets::test {

std::vector<Errors>
refinementStudy(TetrahedralMesh coarse, int refinements,
                const std::map<std::string, SurfaceProjection> &surfaces,
                const std::function<Errors(const TetrahedralMesh &)> &errorsOn) {
  std::vector<Errors> levels;
  TetrahedralMesh mesh = std::move(coarse);
  for (int level = 0; level <= refinements; ++level) {
    if (level > 0) {
      mesh = refineNested(mesh, surfaces);
    }
    levels.push_back(errorsOn(mesh));
  }
  std::cout << "h (m), potential, field, capacitance, nodal potential (relative errors)\n";
  for (const Errors &level : levels) {
    std::cout << level.meanElementSize << ", " << level.potential << ", " << level.field << ", "
              << level.capacitance << ", " << level.nodalPotential << '\n';
  }
  std::cout << "observed orders, coarsest pair first:\n";
  const std::array<std::pair<const char *, double Errors::*>, 4> measures{
      {{"potential", &Errors::potential},
       {"field", &Errors::field},
       {"capacitance", &Errors::capacitance},
       {"nodal potential (reported only)", &Errors::nodalPotential}}};
  for (const auto &[name, measure] : measures) {
    std::cout << "  " << name << ':';
    for (const double order : ordersOf(levels, measure)) {
      std::cout << ' ' << order;
    }
    std::cout << '\n';
  }
  return levels;
}

std::vector<double> ordersOf(std::span<const Errors> levels, double Errors::*measure) {
  std::vector<double> errors;
  std::vector<double> sizes;
  for (const Errors &level : levels) {
    errors.push_back(level.*measure);
    sizes.push_back(level.meanElementSize);
  }
  return observedOrders(errors, sizes);
}

} // namespace ets::test
