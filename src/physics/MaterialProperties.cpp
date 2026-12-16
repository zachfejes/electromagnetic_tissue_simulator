#include "ets/physics/MaterialProperties.hpp"

#include "ets/physics/PhysicalConstants.hpp"
#include "ets/physics/Tensor3.hpp"

namespace ets {

namespace {

Tensor3 scaled(const Tensor3 &tensor, double factor) {
  Tensor3 result = tensor;
  for (double &component : result.components) {
    component *= factor;
  }
  return result;
}

} // namespace

Tensor3 MaterialProperties::permittivity() const noexcept {
  return scaled(relativePermittivity, VACUUM_PERMITTIVITY);
}

Tensor3 MaterialProperties::permeability() const noexcept {
  return scaled(relativePermeability, VACUUM_PERMEABILITY);
}

} // namespace ets
