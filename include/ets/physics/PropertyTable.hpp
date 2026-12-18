#pragma once

/// @file
/// @brief A material property tabulated over frequency, temperature, or both.

#include "ets/physics/FrequencyScale.hpp"
#include "ets/physics/Tensor3.hpp"

#include <optional>
#include <string>
#include <vector>

namespace ets {

/// @brief A material property tabulated over frequency, temperature, or both (D-124).
///
/// A table has a frequency axis @f$ f_0 < f_1 < \dots @f$ (Hz), a temperature axis
/// @f$ T_0 < T_1 < \dots @f$ (K), or both, each with at least two finite points, and one
/// tensor per point (per grid node for both). A table over one variable does not depend on the
/// other. Between points, each of the nine components is interpolated linearly in a coordinate
/// @f$ u @f$ along each axis: on the segment @f$ [x_i, x_{i+1}] @f$ holding @f$ x @f$,
/// @f[ w = \frac{u(x) - u(x_i)}{u(x_{i+1}) - u(x_i)}, \qquad
///     V(x) = (1 - w)\,V_i + w\,V_{i+1}, @f]
/// with @f$ u(f) = \log_{10} f @f$ on a logarithmic frequency axis (the default),
/// @f$ u(f) = f @f$ on a linear one, and @f$ u(T) = T @f$. A grid interpolates along frequency
/// at the two neighbouring temperatures, then along temperature (bilinear interpolation). At a
/// point, @f$ w @f$ is exactly 0 or 1, so the table gives its entry exactly.
///
/// A weighted average of passive tensors is passive, so interpolated values keep the passivity
/// of the entries, which `Material` checks (D-121). Outside the table's range there is no value:
/// `outOfRangeReason` says so, and `Material::evaluate` throws (no clamping or extrapolation).
class PropertyTable {
public:
  /// @brief A table over frequency, the same at every temperature.
  /// @param frequencies The frequency points, in Hz: at least two, finite and strictly
  /// increasing; at least 0 Hz on a linear axis and greater than 0 Hz on a logarithmic one.
  /// @param values One tensor per frequency, in the property's unit.
  /// @param scale How to interpolate between frequency points.
  /// @return The table.
  /// @throws InvalidArgumentError if an axis rule is broken or the number of values differs
  /// from the number of points; the message names the axis and the offending point.
  static PropertyTable overFrequency(std::vector<double> frequencies, std::vector<Tensor3> values,
                                     FrequencyScale scale = FrequencyScale::Logarithmic);

  /// @brief A table over temperature, the same at every frequency.
  /// @param temperatures The temperature points, in K: at least two, finite, greater than 0 K
  /// and strictly increasing.
  /// @param values One tensor per temperature, in the property's unit.
  /// @return The table.
  /// @throws InvalidArgumentError if an axis rule is broken or the number of values differs
  /// from the number of points.
  static PropertyTable overTemperature(std::vector<double> temperatures,
                                       std::vector<Tensor3> values);

  /// @brief A table over a grid of frequencies and temperatures.
  /// @param frequencies The frequency points, in Hz, as for `overFrequency`.
  /// @param temperatures The temperature points, in K, as for `overTemperature`.
  /// @param values The tensors, frequency-major: `values[i * temperatures.size() + j]` is the
  /// value at `frequencies[i]` and `temperatures[j]`, in the property's unit.
  /// @param scale How to interpolate between frequency points.
  /// @return The table.
  /// @throws InvalidArgumentError if an axis rule is broken or the number of values is not the
  /// number of frequencies times the number of temperatures.
  static PropertyTable
  overFrequencyAndTemperature(std::vector<double> frequencies, std::vector<double> temperatures,
                              std::vector<Tensor3> values,
                              FrequencyScale scale = FrequencyScale::Logarithmic);

  /// @brief The interpolated value at a frequency and temperature within the table's range.
  /// @param frequency Frequency, in Hz.
  /// @param temperature Temperature, in K.
  /// @return The interpolated tensor, in the property's unit. Check the point with
  /// `outOfRangeReason` first: outside the range the result is meaningless.
  [[nodiscard]] Tensor3 evaluate(double frequency, double temperature) const;

  /// @brief The table's entries, which `Material` validates at construction.
  /// @return The values, in the order given at construction.
  [[nodiscard]] const std::vector<Tensor3> &entries() const noexcept;

  /// @brief Why a frequency and temperature are outside the table's range, if they are.
  /// @param frequency Frequency, in Hz.
  /// @param temperature Temperature, in K.
  /// @return Nothing if every axis the table has covers the point, endpoints included;
  /// otherwise a reason naming the axis and its range, with a pointer to
  /// `PropertyModel::withStatic` at 0 Hz (D-131).
  [[nodiscard]] std::optional<std::string> outOfRangeReason(double frequency,
                                                            double temperature) const;

private:
  PropertyTable(std::vector<double> frequencies, std::vector<double> temperatures,
                std::vector<Tensor3> values, FrequencyScale scale);

  std::vector<double> frequencies_;  // Hz; empty for a table over temperature only
  std::vector<double> temperatures_; // K; empty for a table over frequency only
  std::vector<Tensor3> values_;      // frequency-major on a grid
  FrequencyScale scale_;
};

} // namespace ets
