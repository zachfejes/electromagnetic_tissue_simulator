#pragma once

/// @file
/// @brief How one material property depends on frequency and temperature.

#include "ets/physics/Tensor3.hpp"

#include <functional>
#include <variant>
#include <vector>

namespace ets {

/// @brief How one material property depends on frequency and temperature (D-123).
///
/// A model is a constant or a formula; tables come with milestone 2, slice 3. A model only
/// produces values: `Material` checks them against the property's rules (D-121), a constant's
/// once at construction and a formula's on every evaluation.
class PropertyModel {
public:
  /// @brief A formula giving the property at a frequency and temperature.
  ///
  /// Its arguments are the frequency @f$ f @f$ in Hz (@f$ f \ge 0 @f$; 0 for statics) and the
  /// temperature @f$ T @f$ in K (@f$ T > 0 @f$); it returns the property's tensor in the
  /// property's unit. It must be pure and safe to call from several threads at once, since
  /// assembly may evaluate materials in parallel. An exception it throws reaches the caller of
  /// `Material::evaluate` unchanged.
  using Formula = std::function<Tensor3(double frequency, double temperature)>;

  /// @brief A property that does not depend on frequency or temperature.
  /// @param value The property's tensor, in the property's unit.
  /// @return The model.
  static PropertyModel constant(Tensor3 value);

  /// @brief A property given by a formula of frequency and temperature.
  /// @param formula The formula; see `Formula` for its contract.
  /// @return The model.
  /// @throws InvalidArgumentError if `formula` is empty.
  static PropertyModel formula(Formula formula);

  /// @brief The property's value at a frequency and temperature, without validation.
  /// @param frequency Frequency, in Hz.
  /// @param temperature Temperature, in K.
  /// @return The property's tensor, in the property's unit. `Material::evaluate` checks the
  /// operating point and the result; this function checks neither.
  [[nodiscard]] Tensor3 evaluate(double frequency, double temperature) const;

  /// @brief The values known without evaluating, which `Material` validates at construction.
  /// @return A constant's value, or nothing for a formula.
  [[nodiscard]] std::vector<Tensor3> knownValues() const;

private:
  explicit PropertyModel(std::variant<Tensor3, Formula> model);

  std::variant<Tensor3, Formula> model_;
};

} // namespace ets
