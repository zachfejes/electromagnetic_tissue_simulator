#include "ets/physics/PropertyModel.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <vector>

namespace {

using ets::PropertyModel;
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

} // namespace
