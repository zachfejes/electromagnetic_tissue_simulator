#include "ets/physics/PropertyTable.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/FrequencyScale.hpp"
#include "ets/physics/Tensor3.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ets {

namespace {

// The segment [axis[lower], axis[lower + 1]] holding x, and the weight of its upper end.
struct Bracket {
  std::size_t lower;
  double weight;
};

// Finds the segment holding x, which must lie within the axis. The search runs over the
// interior points only, so x equal to the last point falls in the last segment.
Bracket bracket(const std::vector<double> &axis, double x, bool logarithmic) {
  const auto upper = std::upper_bound(axis.begin() + 1, axis.end() - 1, x);
  const auto lower = static_cast<std::size_t>(upper - axis.begin()) - 1;
  const auto coordinate = [logarithmic](double value) {
    return logarithmic ? std::log10(value) : value;
  };
  const double start = coordinate(axis[lower]);
  const double end = coordinate(axis[lower + 1]);
  return {lower, (coordinate(x) - start) / (end - start)};
}

// (1 - weight) a + weight b, component by component.
Tensor3 blend(const Tensor3 &a, const Tensor3 &b, double weight) {
  Tensor3 result{};
  for (std::size_t k = 0; k < result.components.size(); ++k) {
    result.components.at(k) = (1.0 - weight) * a.components.at(k) + weight * b.components.at(k);
  }
  return result;
}

enum class Axis : std::uint8_t { Frequency, Temperature };

// Throws InvalidArgumentError unless the axis has at least two finite, strictly increasing
// points within the variable's domain (D-124, D-132).
void checkAxis(const std::vector<double> &axis, Axis kind, FrequencyScale scale) {
  const bool isFrequency = kind == Axis::Frequency;
  const char *name = isFrequency ? "frequency" : "temperature";
  const char *unit = isFrequency ? "Hz" : "K";
  if (axis.size() < 2) {
    throw InvalidArgumentError(std::format(
        "property table: the {} axis needs at least 2 points, got {}", name, axis.size()));
  }
  for (std::size_t i = 0; i < axis.size(); ++i) {
    const double point = axis[i];
    if (!std::isfinite(point)) {
      throw InvalidArgumentError(
          std::format("property table: {} point {} is not finite: {} {}", name, i, point, unit));
    }
    if (isFrequency && scale == FrequencyScale::Logarithmic && point <= 0.0) {
      throw InvalidArgumentError(std::format(
          "property table: frequency point {} is {} Hz, but a logarithmic frequency axis needs "
          "every point above 0 Hz; for 0 Hz, give the property a static model with "
          "PropertyModel::withStatic, or use FrequencyScale::Linear",
          i, point));
    }
    if (isFrequency && point < 0.0) {
      throw InvalidArgumentError(std::format(
          "property table: frequency point {} is {} Hz, but frequencies must be at least 0 Hz", i,
          point));
    }
    if (!isFrequency && point <= 0.0) {
      throw InvalidArgumentError(std::format(
          "property table: temperature point {} is {} K, but temperatures must be above 0 K", i,
          point));
    }
    if (i > 0 && point <= axis[i - 1]) {
      throw InvalidArgumentError(
          std::format("property table: {} point {} ({} {}) is not greater than point {} ({} {}); "
                      "points must be strictly increasing",
                      name, i, point, unit, i - 1, axis[i - 1], unit));
    }
  }
}

// Throws InvalidArgumentError unless a one-axis table has one value per point.
void checkValueCount(const std::vector<double> &axis, const std::vector<Tensor3> &values) {
  if (values.size() != axis.size()) {
    throw InvalidArgumentError(std::format(
        "property table: expected {} values, one per point, got {}", axis.size(), values.size()));
  }
}

} // namespace

PropertyTable::PropertyTable(std::vector<double> frequencies, std::vector<double> temperatures,
                             std::vector<Tensor3> values, FrequencyScale scale)
    : frequencies_(std::move(frequencies)), temperatures_(std::move(temperatures)),
      values_(std::move(values)), scale_(scale) {}

PropertyTable PropertyTable::overFrequency(std::vector<double> frequencies,
                                           std::vector<Tensor3> values, FrequencyScale scale) {
  checkAxis(frequencies, Axis::Frequency, scale);
  checkValueCount(frequencies, values);
  return {std::move(frequencies), {}, std::move(values), scale};
}

PropertyTable PropertyTable::overTemperature(std::vector<double> temperatures,
                                             std::vector<Tensor3> values) {
  checkAxis(temperatures, Axis::Temperature, FrequencyScale::Linear);
  checkValueCount(temperatures, values);
  return {{}, std::move(temperatures), std::move(values), FrequencyScale::Linear};
}

PropertyTable PropertyTable::overFrequencyAndTemperature(std::vector<double> frequencies,
                                                         std::vector<double> temperatures,
                                                         std::vector<Tensor3> values,
                                                         FrequencyScale scale) {
  checkAxis(frequencies, Axis::Frequency, scale);
  checkAxis(temperatures, Axis::Temperature, FrequencyScale::Linear);
  if (values.size() != frequencies.size() * temperatures.size()) {
    throw InvalidArgumentError(
        std::format("property table: expected {} values ({} frequencies × {} temperatures), got {}",
                    frequencies.size() * temperatures.size(), frequencies.size(),
                    temperatures.size(), values.size()));
  }
  return {std::move(frequencies), std::move(temperatures), std::move(values), scale};
}

Tensor3 PropertyTable::evaluate(double frequency, double temperature) const {
  const bool logarithmic = scale_ == FrequencyScale::Logarithmic;
  if (temperatures_.empty()) {
    const Bracket f = bracket(frequencies_, frequency, logarithmic);
    return blend(values_[f.lower], values_[f.lower + 1], f.weight);
  }
  if (frequencies_.empty()) {
    const Bracket t = bracket(temperatures_, temperature, false);
    return blend(values_[t.lower], values_[t.lower + 1], t.weight);
  }
  const Bracket f = bracket(frequencies_, frequency, logarithmic);
  const Bracket t = bracket(temperatures_, temperature, false);
  const std::size_t columns = temperatures_.size();
  const auto at = [this, columns](std::size_t i, std::size_t j) -> const Tensor3 & {
    return values_[(i * columns) + j];
  };
  const Tensor3 atLowerTemperature =
      blend(at(f.lower, t.lower), at(f.lower + 1, t.lower), f.weight);
  const Tensor3 atUpperTemperature =
      blend(at(f.lower, t.lower + 1), at(f.lower + 1, t.lower + 1), f.weight);
  return blend(atLowerTemperature, atUpperTemperature, t.weight);
}

const std::vector<Tensor3> &PropertyTable::entries() const noexcept { return values_; }

std::optional<std::string> PropertyTable::outOfRangeReason(double frequency,
                                                           double temperature) const {
  if (!frequencies_.empty() &&
      (frequency < frequencies_.front() || frequency > frequencies_.back())) {
    std::string reason = std::format("frequency must be within the table's range [{}, {}] Hz",
                                     frequencies_.front(), frequencies_.back());
    if (frequency == 0.0) {
      reason += "; for 0 Hz, give the property a static model with PropertyModel::withStatic";
    }
    return reason;
  }
  if (!temperatures_.empty() &&
      (temperature < temperatures_.front() || temperature > temperatures_.back())) {
    return std::format("temperature must be within the table's range [{}, {}] K",
                       temperatures_.front(), temperatures_.back());
  }
  return std::nullopt;
}

} // namespace ets
