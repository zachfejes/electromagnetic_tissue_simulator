#include "ets/physics/PropertyModel.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/Tensor3.hpp"

#include <utility>
#include <variant>
#include <vector>

namespace ets {

PropertyModel::PropertyModel(std::variant<Tensor3, Formula> model) : model_(std::move(model)) {}

PropertyModel PropertyModel::constant(Tensor3 value) { return PropertyModel(value); }

PropertyModel PropertyModel::formula(Formula formula) {
  if (!formula) {
    throw InvalidArgumentError("property formula is empty: give a callable (f, T) -> Tensor3");
  }
  return PropertyModel(std::move(formula));
}

Tensor3 PropertyModel::evaluate(double frequency, double temperature) const {
  if (const auto *formula = std::get_if<Formula>(&model_)) {
    return (*formula)(frequency, temperature);
  }
  return std::get<Tensor3>(model_);
}

std::vector<Tensor3> PropertyModel::knownValues() const {
  if (const auto *value = std::get_if<Tensor3>(&model_)) {
    return {*value};
  }
  return {};
}

} // namespace ets
