#include "ets/physics/PropertyTable.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/FrequencyScale.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace {

using ets::FrequencyScale;
using ets::PropertyTable;
using ets::Tensor3;
using ::testing::DoubleNear;
using ::testing::HasSubstr;
using ::testing::Optional;
using ::testing::Pointwise;
using ::testing::Property;
using ::testing::Throws;

// Interpolation computes a weight from (log10) axis values and blends two or four entries of
// order 10: rounding error is a few units in the last place, far below this.
constexpr double INTERPOLATION_TOLERANCE = 1e-13;

Tensor3 diagonal(double x, double y, double z) {
  return Tensor3{{x, 0.0, 0.0, 0.0, y, 0.0, 0.0, 0.0, z}};
}

// --- Frequency tables -------------------------------------------------------------------

TEST(PropertyTableFrequency, GivesItsEntriesExactlyAtItsPoints) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  EXPECT_EQ(table.evaluate(10.0, 310.15).components, diagonal(2.0, 2.0, 2.0).components);
  EXPECT_EQ(table.evaluate(1e3, 310.15).components, diagonal(4.0, 4.0, 4.0).components);
}

TEST(PropertyTableFrequency, InterpolatesInLogFrequencyByDefault) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  // 100 Hz is halfway between 10 Hz and 1 kHz in log10 f (1, 2, 3), so the value is the
  // average, 3. Linear in f it would be 2 + 2 × 90/990 ≈ 2.18.
  EXPECT_THAT(table.evaluate(100.0, 310.15).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(3.0, 3.0, 3.0).components));
}

TEST(PropertyTableFrequency, InterpolatesInFrequencyOnALinearScale) {
  const PropertyTable table = PropertyTable::overFrequency(
      {10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)}, FrequencyScale::Linear);

  // 505 Hz is halfway between 10 Hz and 1 kHz in f, so the value is the average, 3.
  EXPECT_THAT(table.evaluate(505.0, 310.15).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(3.0, 3.0, 3.0).components));
}

TEST(PropertyTableFrequency, InterpolatesWithinTheSegmentHoldingTheFrequency) {
  const PropertyTable table = PropertyTable::overFrequency(
      {10.0, 100.0, 1e3},
      {diagonal(1.0, 1.0, 1.0), diagonal(5.0, 5.0, 5.0), diagonal(6.0, 6.0, 6.0)});

  // 10^1.5 Hz is halfway along the first segment in log10 f: (1 + 5) / 2 = 3.
  EXPECT_THAT(table.evaluate(std::pow(10.0, 1.5), 310.15).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(3.0, 3.0, 3.0).components));
  // The interior point gives its own entry.
  EXPECT_EQ(table.evaluate(100.0, 310.15).components, diagonal(5.0, 5.0, 5.0).components);
  // 10^2.5 Hz is halfway along the second segment: (5 + 6) / 2 = 5.5.
  EXPECT_THAT(table.evaluate(std::pow(10.0, 2.5), 310.15).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(5.5, 5.5, 5.5).components));
}

TEST(PropertyTableFrequency, InterpolatesEachComponentSeparately) {
  // Anisotropic, non-symmetric entries.
  const Tensor3 atOneHertz{{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}};
  const Tensor3 atThreeHertz{{3.0, 2.0, 7.0, 0.0, 5.0, 10.0, -1.0, 8.0, 13.0}};
  const PropertyTable table =
      PropertyTable::overFrequency({1.0, 3.0}, {atOneHertz, atThreeHertz}, FrequencyScale::Linear);

  // Halfway: each component is the average of its two entries.
  const Tensor3 expected{{2.0, 2.0, 5.0, 2.0, 5.0, 8.0, 3.0, 8.0, 11.0}};
  EXPECT_THAT(table.evaluate(2.0, 310.15).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), expected.components));
}

TEST(PropertyTableFrequency, DoesNotDependOnTemperature) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  EXPECT_THAT(table.evaluate(100.0, 1.0).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(3.0, 3.0, 3.0).components));
  EXPECT_THAT(table.evaluate(100.0, 1e4).components,
              Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(3.0, 3.0, 3.0).components));
}

// --- Temperature tables -----------------------------------------------------------------

TEST(PropertyTableTemperature, InterpolatesLinearlyInTemperature) {
  const PropertyTable table = PropertyTable::overTemperature(
      {300.0, 320.0}, {diagonal(1.0, 1.0, 1.0), diagonal(2.0, 2.0, 2.0)});

  // 305 K is a quarter of the way: 0.75 × 1 + 0.25 × 2 = 1.25.
  EXPECT_THAT(
      table.evaluate(1e3, 305.0).components,
      Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(1.25, 1.25, 1.25).components));
}

TEST(PropertyTableTemperature, DoesNotDependOnFrequency) {
  const PropertyTable table = PropertyTable::overTemperature(
      {300.0, 320.0}, {diagonal(1.0, 1.0, 1.0), diagonal(2.0, 2.0, 2.0)});

  EXPECT_THAT(
      table.evaluate(0.0, 305.0).components,
      Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(1.25, 1.25, 1.25).components));
  EXPECT_THAT(
      table.evaluate(1e9, 305.0).components,
      Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(1.25, 1.25, 1.25).components));
}

// --- Frequency and temperature grids ----------------------------------------------------

// Entries 1, 2, 3 and 5 at (10 Hz, 300 K), (10 Hz, 320 K), (1 kHz, 300 K), (1 kHz, 320 K):
// frequency-major, values[i * temperatures + j].
PropertyTable sampleGrid() {
  return PropertyTable::overFrequencyAndTemperature(
      {10.0, 1e3}, {300.0, 320.0},
      {diagonal(1.0, 1.0, 1.0), diagonal(2.0, 2.0, 2.0), diagonal(3.0, 3.0, 3.0),
       diagonal(5.0, 5.0, 5.0)});
}

TEST(PropertyTableGrid, StoresValuesFrequencyMajor) {
  const PropertyTable table = sampleGrid();

  EXPECT_EQ(table.evaluate(10.0, 320.0).components, diagonal(2.0, 2.0, 2.0).components);
  EXPECT_EQ(table.evaluate(1e3, 300.0).components, diagonal(3.0, 3.0, 3.0).components);
}

TEST(PropertyTableGrid, InterpolatesBilinearly) {
  const PropertyTable table = sampleGrid();

  // 10^1.5 Hz is a quarter of the way in log10 f, 315 K three quarters of the way in T.
  // At 300 K: 0.75 × 1 + 0.25 × 3 = 1.5; at 320 K: 0.75 × 2 + 0.25 × 5 = 2.75;
  // then 0.25 × 1.5 + 0.75 × 2.75 = 2.4375. (Swapping the two weights would give 2.9375.)
  EXPECT_THAT(
      table.evaluate(std::pow(10.0, 1.5), 315.0).components,
      Pointwise(DoubleNear(INTERPOLATION_TOLERANCE), diagonal(2.4375, 2.4375, 2.4375).components));
}

// --- Range --------------------------------------------------------------------------------

TEST(PropertyTableRange, IncludesTheFrequencyEndpoints) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  EXPECT_EQ(table.outOfRangeReason(10.0, 310.15), std::nullopt);
  EXPECT_EQ(table.outOfRangeReason(100.0, 310.15), std::nullopt);
  EXPECT_EQ(table.outOfRangeReason(1e3, 310.15), std::nullopt);
}

TEST(PropertyTableRange, ExcludesFrequenciesOutsideTheTable) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  EXPECT_THAT(table.outOfRangeReason(9.99, 310.15),
              Optional(HasSubstr("frequency must be within the table's range [10, 1000] Hz")));
  EXPECT_THAT(table.outOfRangeReason(1000.01, 310.15),
              Optional(HasSubstr("frequency must be within the table's range [10, 1000] Hz")));
  // The pointer to a static model is only for 0 Hz.
  EXPECT_THAT(table.outOfRangeReason(9.99, 310.15),
              Optional(::testing::Not(HasSubstr("withStatic"))));
}

TEST(PropertyTableRange, PointsToAStaticModelAtZeroHertz) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  EXPECT_THAT(table.outOfRangeReason(0.0, 310.15),
              Optional(HasSubstr("frequency must be within the table's range [10, 1000] Hz; for "
                                 "0 Hz, give the property a static model with "
                                 "PropertyModel::withStatic")));
}

TEST(PropertyTableRange, FrequencyTableHasNoTemperatureRange) {
  const PropertyTable table =
      PropertyTable::overFrequency({10.0, 1e3}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});

  EXPECT_EQ(table.outOfRangeReason(100.0, 1.0), std::nullopt);
  EXPECT_EQ(table.outOfRangeReason(100.0, 1e4), std::nullopt);
}

TEST(PropertyTableRange, ExcludesTemperaturesOutsideTheTable) {
  const PropertyTable table = PropertyTable::overTemperature(
      {300.0, 320.0}, {diagonal(1.0, 1.0, 1.0), diagonal(2.0, 2.0, 2.0)});

  EXPECT_EQ(table.outOfRangeReason(1e3, 300.0), std::nullopt);
  EXPECT_EQ(table.outOfRangeReason(1e3, 320.0), std::nullopt);
  EXPECT_THAT(table.outOfRangeReason(1e3, 299.0),
              Optional(HasSubstr("temperature must be within the table's range [300, 320] K")));
  EXPECT_THAT(table.outOfRangeReason(1e3, 321.0),
              Optional(HasSubstr("temperature must be within the table's range [300, 320] K")));
}

TEST(PropertyTableRange, TemperatureTableHasNoFrequencyRange) {
  const PropertyTable table = PropertyTable::overTemperature(
      {300.0, 320.0}, {diagonal(1.0, 1.0, 1.0), diagonal(2.0, 2.0, 2.0)});

  EXPECT_EQ(table.outOfRangeReason(0.0, 310.0), std::nullopt);
  EXPECT_EQ(table.outOfRangeReason(1e9, 310.0), std::nullopt);
}

TEST(PropertyTableRange, GridChecksBothAxes) {
  const PropertyTable table = sampleGrid();

  EXPECT_EQ(table.outOfRangeReason(100.0, 310.0), std::nullopt);
  EXPECT_THAT(table.outOfRangeReason(5.0, 310.0),
              Optional(HasSubstr("frequency must be within the table's range [10, 1000] Hz")));
  EXPECT_THAT(table.outOfRangeReason(100.0, 330.0),
              Optional(HasSubstr("temperature must be within the table's range [300, 320] K")));
}

// --- Accepted and rejected axes ---------------------------------------------------------

TEST(PropertyTableAxes, LinearFrequencyAxisMayStartAtZeroHertz) {
  const PropertyTable table = PropertyTable::overFrequency(
      {0.0, 10.0}, {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)}, FrequencyScale::Linear);

  EXPECT_EQ(table.outOfRangeReason(0.0, 310.15), std::nullopt);
  EXPECT_EQ(table.evaluate(0.0, 310.15).components, diagonal(2.0, 2.0, 2.0).components);
}

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INF = std::numeric_limits<double>::infinity();
const Tensor3 ENTRY = diagonal(1.0, 1.0, 1.0);

// A table that must be rejected, and the message part expected.
struct InvalidTableCase {
  std::string label;
  std::function<PropertyTable()> build;
  std::string expectedMessagePart;
};

// GoogleTest finds the printer by this name.
// NOLINTNEXTLINE(readability-identifier-naming)
void PrintTo(const InvalidTableCase &invalid, std::ostream *os) { *os << invalid.label; }

class PropertyTableInvalid : public ::testing::TestWithParam<InvalidTableCase> {};

TEST_P(PropertyTableInvalid, IsRejectedWithAMessageNamingTheProblem) {
  const InvalidTableCase &invalid = GetParam();

  EXPECT_THAT(invalid.build,
              Throws<ets::InvalidArgumentError>(Property(&ets::InvalidArgumentError::what,
                                                         HasSubstr(invalid.expectedMessagePart))));
}

INSTANTIATE_TEST_SUITE_P(
    PropertyTable, PropertyTableInvalid,
    ::testing::Values(
        InvalidTableCase{"OneFrequency",
                         [] { return PropertyTable::overFrequency({10.0}, {ENTRY}); },
                         "property table: the frequency axis needs at least 2 points, got 1"},
        InvalidTableCase{"OneTemperature",
                         [] { return PropertyTable::overTemperature({300.0}, {ENTRY}); },
                         "property table: the temperature axis needs at least 2 points, got 1"},
        InvalidTableCase{"GridWithOneTemperature",
                         [] {
                           return PropertyTable::overFrequencyAndTemperature({10.0, 1e3}, {300.0},
                                                                             {ENTRY, ENTRY});
                         },
                         "property table: the temperature axis needs at least 2 points, got 1"},
        InvalidTableCase{
            "NanFrequency",
            [] { return PropertyTable::overFrequency({10.0, NOT_A_NUMBER}, {ENTRY, ENTRY}); },
            "property table: frequency point 1 is not finite: nan Hz"},
        InvalidTableCase{
            "InfiniteTemperature",
            [] { return PropertyTable::overTemperature({300.0, INF}, {ENTRY, ENTRY}); },
            "property table: temperature point 1 is not finite: inf K"},
        InvalidTableCase{
            "ZeroOnLogarithmicAxis",
            [] { return PropertyTable::overFrequency({0.0, 10.0}, {ENTRY, ENTRY}); },
            "property table: frequency point 0 is 0 Hz, but a logarithmic frequency axis needs "
            "every point above 0 Hz; for 0 Hz, give the property a static model with "
            "PropertyModel::withStatic, or use FrequencyScale::Linear"},
        InvalidTableCase{
            "NegativeOnLogarithmicAxis",
            [] { return PropertyTable::overFrequency({-1.0, 10.0}, {ENTRY, ENTRY}); },
            "property table: frequency point 0 is -1 Hz, but a logarithmic frequency axis needs "
            "every point above 0 Hz"},
        InvalidTableCase{"NegativeOnLinearAxis",
                         [] {
                           return PropertyTable::overFrequency({-1.0, 10.0}, {ENTRY, ENTRY},
                                                               FrequencyScale::Linear);
                         },
                         "property table: frequency point 0 is -1 Hz, but frequencies must be "
                         "at least 0 Hz"},
        InvalidTableCase{
            "ZeroTemperature",
            [] { return PropertyTable::overTemperature({0.0, 300.0}, {ENTRY, ENTRY}); },
            "property table: temperature point 0 is 0 K, but temperatures must be above 0 K"},
        InvalidTableCase{
            "RepeatedFrequency",
            [] { return PropertyTable::overFrequency({10.0, 10.0}, {ENTRY, ENTRY}); },
            "property table: frequency point 1 (10 Hz) is not greater than point 0 (10 Hz); "
            "points must be strictly increasing"},
        InvalidTableCase{
            "DecreasingTemperature",
            [] { return PropertyTable::overTemperature({320.0, 300.0}, {ENTRY, ENTRY}); },
            "property table: temperature point 1 (300 K) is not greater than point 0 (320 K); "
            "points must be strictly increasing"},
        InvalidTableCase{
            "TooFewValues",
            [] { return PropertyTable::overFrequency({10.0, 100.0, 1e3}, {ENTRY, ENTRY}); },
            "property table: expected 3 values, one per point, got 2"},
        InvalidTableCase{
            "TooManyValues",
            [] { return PropertyTable::overTemperature({300.0, 320.0}, {ENTRY, ENTRY, ENTRY}); },
            "property table: expected 2 values, one per point, got 3"},
        InvalidTableCase{"GridWithTooFewValues",
                         [] {
                           return PropertyTable::overFrequencyAndTemperature(
                               {10.0, 1e3}, {300.0, 320.0}, {ENTRY, ENTRY, ENTRY});
                         },
                         "property table: expected 4 values (2 frequencies × 2 temperatures), "
                         "got 3"}),
    [](const ::testing::TestParamInfo<InvalidTableCase> &paramInfo) {
      return paramInfo.param.label;
    });

} // namespace
