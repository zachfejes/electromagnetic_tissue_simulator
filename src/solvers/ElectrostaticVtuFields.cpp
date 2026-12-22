#include "ets/solvers/ElectrostaticVtuFields.hpp"

#include "ets/core/FieldLocation.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuField.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <vector>

namespace ets {

namespace {

// The components of `vectors`, x, y and z of the first, then of the next.
std::vector<double> flattened(const std::vector<Vector3> &vectors) {
  std::vector<double> values;
  values.reserve(3 * vectors.size());
  for (const Vector3 &vector : vectors) {
    values.insert(values.end(), {vector.x, vector.y, vector.z});
  }
  return values;
}

} // namespace

std::vector<VtuField> vtuFields(const ElectrostaticSolution &solution) {
  return {
      {.name = "potential",
       .location = FieldLocation::Point,
       .components = 1,
       .values = solution.potential},
      {.name = "electricField",
       .location = FieldLocation::Cell,
       .components = 3,
       .values = flattened(solution.electricField)},
      {.name = "displacement",
       .location = FieldLocation::Cell,
       .components = 3,
       .values = flattened(solution.displacement)},
  };
}

} // namespace ets
