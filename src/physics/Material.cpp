#include "ets/physics/Material.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/Tensor3.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>

namespace ets {

namespace {

// What D-121 requires of a property's symmetric part.
enum class Requirement : std::uint8_t { PositiveSemidefinite, PositiveDefinite };

struct PropertyRule {
  const char *name;
  const char *unitSuffix; // " S/m", or "" for a dimensionless property
  Requirement requirement;
};

constexpr PropertyRule CONDUCTIVITY{"conductivity", " S/m", Requirement::PositiveSemidefinite};
constexpr PropertyRule RELATIVE_PERMITTIVITY{"relative permittivity", "",
                                             Requirement::PositiveDefinite};
constexpr PropertyRule RELATIVE_PERMEABILITY{"relative permeability", "",
                                             Requirement::PositiveDefinite};

// Throws InvalidArgumentError if a value of the property breaks D-121. `where` says which
// value: empty for a value known at construction, or the operating point for a formula's.
void checkValue(const std::string &material, const PropertyRule &rule, const Tensor3 &value,
                const std::string &where = "") {
  const std::string subject = std::format("material \"{}\": {}{}", material, rule.name, where);
  if (!std::ranges::all_of(value.components, [](double c) { return std::isfinite(c); })) {
    throw InvalidArgumentError(subject + " has a non-finite component");
  }
  const bool positiveSemidefinite = rule.requirement == Requirement::PositiveSemidefinite;
  const bool valid =
      positiveSemidefinite ? value.isPositiveSemidefinite() : value.isPositiveDefinite();
  if (!valid) {
    throw InvalidArgumentError(
        std::format("{} is not positive {}: smallest eigenvalue of its symmetric part is {:.6g}{}",
                    subject, positiveSemidefinite ? "semidefinite" : "definite",
                    value.symmetricPartEigenvalues()[0], rule.unitSuffix));
  }
}

void checkKnownValues(const std::string &material, const PropertyRule &rule,
                      const PropertyModel &model) {
  for (const Tensor3 &value : model.knownValues()) {
    checkValue(material, rule, value);
  }
}

// Evaluates one property: throws InvalidArgumentError if the operating point is outside the
// model's range (a table's, D-124) or the value breaks D-121, else returns the value. The range
// is checked first, so an out-of-range point is never extrapolated.
Tensor3 evaluateProperty(const std::string &material, const PropertyRule &rule,
                         const PropertyModel &model, double frequency, double temperature,
                         const std::string &where) {
  if (const std::optional<std::string> reason = model.outOfRangeReason(frequency, temperature)) {
    throw InvalidArgumentError(std::format("material \"{}\": {}{} is out of range: {}", material,
                                           rule.name, where, *reason));
  }
  Tensor3 value = model.evaluate(frequency, temperature);
  checkValue(material, rule, value, where);
  return value;
}

} // namespace

Material::Material(std::string name, PropertyModel conductivity, PropertyModel relativePermittivity,
                   PropertyModel relativePermeability)
    : name_(std::move(name)), conductivity_(std::move(conductivity)),
      relativePermittivity_(std::move(relativePermittivity)),
      relativePermeability_(std::move(relativePermeability)) {
  if (name_.empty()) {
    throw InvalidArgumentError("material name is empty");
  }
  checkKnownValues(name_, CONDUCTIVITY, conductivity_);
  checkKnownValues(name_, RELATIVE_PERMITTIVITY, relativePermittivity_);
  checkKnownValues(name_, RELATIVE_PERMEABILITY, relativePermeability_);
}

Material Material::vacuum(std::string name) {
  return {std::move(name), PropertyModel::constant(Tensor3::isotropic(0.0)),
          PropertyModel::constant(Tensor3::isotropic(1.0)),
          PropertyModel::constant(Tensor3::isotropic(1.0))};
}

const std::string &Material::name() const noexcept { return name_; }

MaterialProperties Material::evaluate(double frequency, double temperature) const {
  if (!std::isfinite(frequency) || frequency < 0.0) {
    throw InvalidArgumentError(
        std::format("material \"{}\": frequency must be finite and at least 0 Hz, got {} Hz", name_,
                    frequency));
  }
  if (!std::isfinite(temperature) || temperature <= 0.0) {
    throw InvalidArgumentError(
        std::format("material \"{}\": temperature must be finite and greater than 0 K, got {} K",
                    name_, temperature));
  }
  const std::string where = std::format(" at f = {} Hz, T = {} K", frequency, temperature);
  return {evaluateProperty(name_, CONDUCTIVITY, conductivity_, frequency, temperature, where),
          evaluateProperty(name_, RELATIVE_PERMITTIVITY, relativePermittivity_, frequency,
                           temperature, where),
          evaluateProperty(name_, RELATIVE_PERMEABILITY, relativePermeability_, frequency,
                           temperature, where)};
}

} // namespace ets
