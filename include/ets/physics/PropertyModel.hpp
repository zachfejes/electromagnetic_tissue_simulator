#pragma once

/// @file
/// @brief How one material property depends on frequency and temperature.

#include "ets/physics/PropertyTable.hpp"
#include "ets/physics/Tensor3.hpp"

#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ets {

/// @brief How one material property depends on frequency and temperature (D-123).
///
/// A model is a constant, a formula or a table, optionally with a separate static model used at
/// @f$ f = 0 @f$ (D-131). A model only produces values: `Material` checks them against the
/// property's rules (D-121), the known ones (a constant, a table's entries) at construction and
/// every evaluated one on each evaluation, and checks a table's range before evaluating it.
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

  /// @brief A property tabulated over frequency, temperature, or both.
  /// @param table The table; see `PropertyTable` for its interpolation and range.
  /// @return The model.
  static PropertyModel table(PropertyTable table);

  /// @brief This model with a separate static model, used at @f$ f = 0 @f$ (D-131).
  ///
  /// The static model is evaluated at @f$ (0, T) @f$, so it may depend on temperature; this
  /// model is used at every @f$ f > 0 @f$. Use it where DC data comes from a different source
  /// from the frequency data, or where a logarithmic table has no value at 0 Hz. A frequency
  /// between 0 Hz and a table's first point stays out of range.
  /// @param staticModel The model to use at 0 Hz, in the same unit as this one.
  /// @return A copy of this model with the static model; this model is unchanged. If
  /// `staticModel` has a static model of its own, that one is used, since it is what
  /// `staticModel` gives at 0 Hz.
  /// @throws InvalidArgumentError if this model already has a static model.
  [[nodiscard]] PropertyModel withStatic(PropertyModel staticModel) const;

  /// @brief Why a frequency and temperature are outside the model's range, if they are.
  /// @param frequency Frequency, in Hz.
  /// @param temperature Temperature, in K.
  /// @return Nothing for a constant or a formula, or for a table that covers the point; the
  /// table's reason otherwise. At 0 Hz the static model's range is used, if there is one.
  [[nodiscard]] std::optional<std::string> outOfRangeReason(double frequency,
                                                            double temperature) const;

  /// @brief The property's value at a frequency and temperature, without validation.
  /// @param frequency Frequency, in Hz.
  /// @param temperature Temperature, in K.
  /// @return The property's tensor, in the property's unit: the static model's at 0 Hz if
  /// there is one. `Material::evaluate` checks the operating point, the range and the result;
  /// this function checks none of them.
  [[nodiscard]] Tensor3 evaluate(double frequency, double temperature) const;

  /// @brief The values known without evaluating, which `Material` validates at construction.
  /// @return A constant's value, a table's entries, or nothing for a formula, followed by the
  /// static model's known values, if there is one.
  [[nodiscard]] std::vector<Tensor3> knownValues() const;

private:
  // Where a model's values come from.
  using Source = std::variant<Tensor3, Formula, PropertyTable>;

  explicit PropertyModel(Source model);

  static Tensor3 evaluateSource(const Source &source, double frequency, double temperature);
  static std::optional<std::string> sourceRangeReason(const Source &source, double frequency,
                                                      double temperature);
  static void appendKnownValues(const Source &source, std::vector<Tensor3> &values);

  Source model_;
  std::optional<Source> static_; // used at f = 0 (D-131)
};

} // namespace ets
