#include "ets/physics/PropertyModel.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/PropertyTable.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace {

using ets::PropertyModel;
using ets::PropertyTable;
using ets::Tensor3;

// An anisotropic, non-symmetric tensor, so every component is checked.
const Tensor3 SAMPLE{{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}};

TEST(PropertyModelConstant, EvaluatesToItsValueAtAnyFrequencyAndTemperature) {
  const PropertyModel model = PropertyModel::constant(SAMPLE);

  EXPECT_EQ(model.evaluate(0.0, 293.15).components, SAMPLE.components);
  EXPECT_EQ(model.evaluate(1e6, 310.15).components, SAMPLE.components);
}

TEST(PropertyModelFormula, EvaluatesTheFormulaAtTheFrequencyAndTemperature) {
  // The formula puts f and T in different places, so swapping them would show.
  const PropertyModel model = PropertyModel::formula([](double frequency, double temperature) {
    return Tensor3{{frequency, 0.0, 0.0, 0.0, temperature, 0.0, 0.0, 0.0, 1.0}};
  });

  const Tensor3 expected{{1e3, 0.0, 0.0, 0.0, 310.15, 0.0, 0.0, 0.0, 1.0}};
  EXPECT_EQ(model.evaluate(1e3, 310.15).components, expected.components);
}

TEST(PropertyModelFormula, EmptyFormulaIsRejected) {
  EXPECT_THAT(
      [] { (void)PropertyModel::formula(PropertyModel::Formula{}); },
      ::testing::Throws<ets::InvalidArgumentError>(::testing::Property(
          &ets::InvalidArgumentError::what, ::testing::HasSubstr("property formula is empty"))));
}

TEST(PropertyModelKnownValues, ConstantKnowsItsValue) {
  const std::vector<Tensor3> values = PropertyModel::constant(SAMPLE).knownValues();

  ASSERT_EQ(values.size(), 1U);
  EXPECT_EQ(values.front().components, SAMPLE.components);
}

TEST(PropertyModelKnownValues, FormulaKnowsNoValues) {
  const PropertyModel model =
      PropertyModel::formula([](double /*frequency*/, double /*temperature*/) { return SAMPLE; });

  EXPECT_TRUE(model.knownValues().empty());
}

Tensor3 diagonal(double x, double y, double z) {
  return Tensor3{{x, 0.0, 0.0, 0.0, y, 0.0, 0.0, 0.0, z}};
}

// A logarithmic frequency table: 2 at 10 Hz, 4 at 1 kHz.
PropertyTable sampleTable() {
  return PropertyTable::overFrequency({10.0, 1e3},
                                      {diagonal(2.0, 2.0, 2.0), diagonal(4.0, 4.0, 4.0)});
}

// A formula that puts f and T in different components, to show what it was called with.
PropertyModel echoFormula() {
  return PropertyModel::formula([](double frequency, double temperature) {
    return Tensor3{{frequency, 0.0, 0.0, 0.0, temperature, 0.0, 0.0, 0.0, 1.0}};
  });
}

// Interpolating 100 Hz between 10 Hz and 1 kHz in log10 f is rounding only.
constexpr double INTERPOLATION_TOLERANCE = 1e-13;

TEST(PropertyModelTable, EvaluatesTheTable) {
  const PropertyModel model = PropertyModel::table(sampleTable());

  // 100 Hz is halfway in log10 f: (2 + 4) / 2 = 3.
  EXPECT_THAT(model.evaluate(100.0, 310.15).components,
              ::testing::Pointwise(::testing::DoubleNear(INTERPOLATION_TOLERANCE),
                                   diagonal(3.0, 3.0, 3.0).components));
}

TEST(PropertyModelTable, KnowsItsEntries) {
  const std::vector<Tensor3> values = PropertyModel::table(sampleTable()).knownValues();

  ASSERT_EQ(values.size(), 2U);
  EXPECT_EQ(values[0].components, diagonal(2.0, 2.0, 2.0).components);
  EXPECT_EQ(values[1].components, diagonal(4.0, 4.0, 4.0).components);
}

TEST(PropertyModelTable, ReportsTheTablesRange) {
  const PropertyModel model = PropertyModel::table(sampleTable());

  EXPECT_EQ(model.outOfRangeReason(100.0, 310.15), std::nullopt);
  EXPECT_THAT(model.outOfRangeReason(5.0, 310.15),
              ::testing::Optional(::testing::HasSubstr(
                  "frequency must be within the table's range [10, 1000] Hz")));
}

TEST(PropertyModelRange, ConstantAndFormulaHaveNoRange) {
  EXPECT_EQ(PropertyModel::constant(SAMPLE).outOfRangeReason(1e9, 1.0), std::nullopt);
  EXPECT_EQ(echoFormula().outOfRangeReason(1e9, 1.0), std::nullopt);
}

TEST(PropertyModelStatic, UsesTheStaticModelAtZeroHertzAtTheTemperature) {
  const PropertyModel model = PropertyModel::table(sampleTable()).withStatic(echoFormula());

  // The static formula is called with f = 0 and the temperature.
  const Tensor3 expected{{0.0, 0.0, 0.0, 0.0, 300.0, 0.0, 0.0, 0.0, 1.0}};
  EXPECT_EQ(model.evaluate(0.0, 300.0).components, expected.components);
}

TEST(PropertyModelStatic, UsesTheMainModelAboveZeroHertz) {
  const PropertyModel model =
      PropertyModel::constant(diagonal(5.0, 5.0, 5.0)).withStatic(echoFormula());

  EXPECT_EQ(model.evaluate(1e-3, 300.0).components, diagonal(5.0, 5.0, 5.0).components);
}

TEST(PropertyModelStatic, TakesTheRangeAtZeroHertzFromTheStaticModel) {
  const PropertyModel model = PropertyModel::table(sampleTable()).withStatic(echoFormula());

  EXPECT_EQ(model.outOfRangeReason(0.0, 300.0), std::nullopt);
  EXPECT_THAT(model.outOfRangeReason(5.0, 300.0),
              ::testing::Optional(::testing::HasSubstr(
                  "frequency must be within the table's range [10, 1000] Hz")));
}

TEST(PropertyModelStatic, KnownValuesIncludeTheStaticModels) {
  const std::vector<Tensor3> values =
      PropertyModel::constant(diagonal(5.0, 5.0, 5.0))
          .withStatic(PropertyModel::constant(diagonal(7.0, 7.0, 7.0)))
          .knownValues();

  ASSERT_EQ(values.size(), 2U);
  EXPECT_EQ(values[0].components, diagonal(5.0, 5.0, 5.0).components);
  EXPECT_EQ(values[1].components, diagonal(7.0, 7.0, 7.0).components);
}

TEST(PropertyModelStatic, UsesTheStaticModelsOwnStaticModelAtZeroHertz) {
  // At 0 Hz the static model would give its own static value, so that is what is used.
  const PropertyModel staticModel =
      PropertyModel::constant(diagonal(7.0, 7.0, 7.0))
          .withStatic(PropertyModel::constant(diagonal(9.0, 9.0, 9.0)));
  const PropertyModel model =
      PropertyModel::constant(diagonal(5.0, 5.0, 5.0)).withStatic(staticModel);

  EXPECT_EQ(model.evaluate(0.0, 300.0).components, diagonal(9.0, 9.0, 9.0).components);
  const std::vector<Tensor3> values = model.knownValues();
  ASSERT_EQ(values.size(), 2U);
  EXPECT_EQ(values[0].components, diagonal(5.0, 5.0, 5.0).components);
  EXPECT_EQ(values[1].components, diagonal(9.0, 9.0, 9.0).components);
}

TEST(PropertyModelStatic, SecondStaticModelIsRejected) {
  const PropertyModel model =
      PropertyModel::constant(diagonal(5.0, 5.0, 5.0)).withStatic(echoFormula());

  EXPECT_THAT([&model] { (void)model.withStatic(echoFormula()); },
              ::testing::Throws<ets::InvalidArgumentError>(::testing::Property(
                  &ets::InvalidArgumentError::what,
                  ::testing::HasSubstr("property model already has a static model"))));
}

} // namespace
