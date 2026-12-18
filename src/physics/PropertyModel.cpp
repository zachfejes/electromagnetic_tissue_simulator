#include "ets/physics/PropertyModel.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/PropertyTable.hpp"
#include "ets/physics/Tensor3.hpp"

#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace ets {

PropertyModel::PropertyModel(Source model) : model_(std::move(model)) {}

PropertyModel PropertyModel::constant(Tensor3 value) { return PropertyModel(value); }

PropertyModel PropertyModel::formula(Formula formula) {
  if (!formula) {
    throw InvalidArgumentError("property formula is empty: give a callable (f, T) -> Tensor3");
  }
  return PropertyModel(std::move(formula));
}

PropertyModel PropertyModel::table(PropertyTable table) { return PropertyModel(std::move(table)); }

PropertyModel PropertyModel::withStatic(PropertyModel staticModel) const {
  if (static_) {
    throw InvalidArgumentError(
        "property model already has a static model: give withStatic at most once per model");
  }
  PropertyModel result = *this;
  // At 0 Hz, staticModel gives its own static model's value if it has one.
  result.static_ =
      staticModel.static_ ? std::move(*staticModel.static_) : std::move(staticModel.model_);
  return result;
}

std::optional<std::string> PropertyModel::outOfRangeReason(double frequency,
                                                           double temperature) const {
  if (frequency == 0.0 && static_) {
    return sourceRangeReason(*static_, 0.0, temperature);
  }
  return sourceRangeReason(model_, frequency, temperature);
}

Tensor3 PropertyModel::evaluate(double frequency, double temperature) const {
  if (frequency == 0.0 && static_) {
    return evaluateSource(*static_, 0.0, temperature);
  }
  return evaluateSource(model_, frequency, temperature);
}

std::vector<Tensor3> PropertyModel::knownValues() const {
  std::vector<Tensor3> values;
  appendKnownValues(model_, values);
  if (static_) {
    appendKnownValues(*static_, values);
  }
  return values;
}

Tensor3 PropertyModel::evaluateSource(const Source &source, double frequency, double temperature) {
  if (const auto *formula = std::get_if<Formula>(&source)) {
    return (*formula)(frequency, temperature);
  }
  if (const auto *table = std::get_if<PropertyTable>(&source)) {
    return table->evaluate(frequency, temperature);
  }
  return std::get<Tensor3>(source);
}

std::optional<std::string> PropertyModel::sourceRangeReason(const Source &source, double frequency,
                                                            double temperature) {
  if (const auto *table = std::get_if<PropertyTable>(&source)) {
    return table->outOfRangeReason(frequency, temperature);
  }
  return std::nullopt;
}

void PropertyModel::appendKnownValues(const Source &source, std::vector<Tensor3> &values) {
  if (const auto *value = std::get_if<Tensor3>(&source)) {
    values.push_back(*value);
  } else if (const auto *table = std::get_if<PropertyTable>(&source)) {
    values.insert(values.end(), table->entries().begin(), table->entries().end());
  }
}

} // namespace ets
