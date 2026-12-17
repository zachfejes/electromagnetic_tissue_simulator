#include "ets/physics/Material.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/PropertyTable.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using ets::InvalidArgumentError;
using ets::Material;
using ets::MaterialProperties;
using ets::PropertyModel;
using ets::Tensor3;
using ::testing::HasSubstr;
using ::testing::Property;
using ::testing::Throws;

Tensor3 diagonal(double x, double y, double z) {
  return Tensor3{{x, 0.0, 0.0, 0.0, y, 0.0, 0.0, 0.0, z}};
}

// Distinct, valid values for each property, so a mix-up would show.
const Tensor3 CONDUCTIVITY = diagonal(1.0, 2.0, 3.0);
const Tensor3 RELATIVE_PERMITTIVITY = diagonal(4.0, 5.0, 6.0);
const Tensor3 RELATIVE_PERMEABILITY = diagonal(7.0, 8.0, 9.0);

Material constantMaterial(const std::string &name) {
  return {name, PropertyModel::constant(CONDUCTIVITY),
          PropertyModel::constant(RELATIVE_PERMITTIVITY),
          PropertyModel::constant(RELATIVE_PERMEABILITY)};
}

// Matches a string that contains every one of the parts.
::testing::Matcher<std::string> containsAll(const std::vector<std::string> &parts) {
  std::vector<::testing::Matcher<std::string>> matchers;
  matchers.reserve(parts.size());
  for (const std::string &part : parts) {
    matchers.push_back(HasSubstr(part));
  }
  return ::testing::AllOfArray(matchers);
}

TEST(MaterialConstruction, KeepsItsName) { EXPECT_EQ(constantMaterial("muscle").name(), "muscle"); }

TEST(MaterialConstruction, EmptyNameIsRejected) {
  EXPECT_THAT([] { (void)constantMaterial(""); },
              Throws<InvalidArgumentError>(
                  Property(&InvalidArgumentError::what, HasSubstr("material name is empty"))));
}

// A constant property that fails D-121, and the message parts expected.
struct InvalidConstantCase {
  std::string label;
  Tensor3 conductivity;
  Tensor3 relativePermittivity;
  Tensor3 relativePermeability;
  std::vector<std::string> messageParts;
};

// GoogleTest finds the printer by this name.
// NOLINTNEXTLINE(readability-identifier-naming)
void PrintTo(const InvalidConstantCase &invalid, std::ostream *os) { *os << invalid.label; }

class MaterialInvalidConstant : public ::testing::TestWithParam<InvalidConstantCase> {};

TEST_P(MaterialInvalidConstant, IsRejectedAtConstructionNamingMaterialAndProperty) {
  const InvalidConstantCase &invalid = GetParam();

  EXPECT_THAT(
      [&invalid] {
        (void)Material("muscle", PropertyModel::constant(invalid.conductivity),
                       PropertyModel::constant(invalid.relativePermittivity),
                       PropertyModel::constant(invalid.relativePermeability));
      },
      Throws<InvalidArgumentError>(
          Property(&InvalidArgumentError::what, containsAll(invalid.messageParts))));
}

// Symmetric, eigenvalues -0.4, 0.1 and 0.6.
const Tensor3 INDEFINITE{{0.1, 0.5, 0.0, 0.5, 0.1, 0.0, 0.0, 0.0, 0.1}};
constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INF = std::numeric_limits<double>::infinity();

INSTANTIATE_TEST_SUITE_P(
    Material, MaterialInvalidConstant,
    ::testing::Values(
        InvalidConstantCase{"IndefiniteConductivity",
                            INDEFINITE,
                            RELATIVE_PERMITTIVITY,
                            RELATIVE_PERMEABILITY,
                            {"material \"muscle\": conductivity is not positive semidefinite",
                             "smallest eigenvalue of its symmetric part is -0.4 S/m"}},
        InvalidConstantCase{"SingularPermittivity",
                            CONDUCTIVITY,
                            diagonal(1.0, 1.0, 0.0),
                            RELATIVE_PERMEABILITY,
                            {"material \"muscle\": relative permittivity is not positive definite",
                             "smallest eigenvalue of its symmetric part is 0"}},
        InvalidConstantCase{"NegativePermeability",
                            CONDUCTIVITY,
                            RELATIVE_PERMITTIVITY,
                            Tensor3::isotropic(-1.0),
                            {"material \"muscle\": relative permeability is not positive definite",
                             "smallest eigenvalue of its symmetric part is -1"}},
        InvalidConstantCase{"NonFiniteConductivity",
                            diagonal(1.0, NOT_A_NUMBER, 1.0),
                            RELATIVE_PERMITTIVITY,
                            RELATIVE_PERMEABILITY,
                            {"material \"muscle\": conductivity has a non-finite component"}},
        InvalidConstantCase{
            "NonFinitePermittivity",
            CONDUCTIVITY,
            diagonal(1.0, 1.0, INF),
            RELATIVE_PERMEABILITY,
            {"material \"muscle\": relative permittivity has a non-finite component"}}),
    [](const ::testing::TestParamInfo<InvalidConstantCase> &paramInfo) {
      return paramInfo.param.label;
    });

TEST(MaterialEvaluation, GivesEachPropertyFromItsModel) {
  const MaterialProperties properties = constantMaterial("muscle").evaluate(1e3, 310.15);

  EXPECT_EQ(properties.conductivity.components, CONDUCTIVITY.components);
  EXPECT_EQ(properties.relativePermittivity.components, RELATIVE_PERMITTIVITY.components);
  EXPECT_EQ(properties.relativePermeability.components, RELATIVE_PERMEABILITY.components);
}

TEST(MaterialEvaluation, PassesTheFrequencyAndTemperatureToFormulas) {
  // Conductivity grows with frequency along x and with temperature along y.
  const auto conductivity = [](double frequency, double temperature) {
    return diagonal(1e-3 * frequency, 1e-3 * temperature, 1.0);
  };
  const Material material("muscle", PropertyModel::formula(conductivity),
                          PropertyModel::constant(RELATIVE_PERMITTIVITY),
                          PropertyModel::constant(RELATIVE_PERMEABILITY));

  EXPECT_EQ(material.evaluate(2e3, 310.15).conductivity.components,
            conductivity(2e3, 310.15).components);
}

TEST(MaterialEvaluation, AcceptsANonSymmetricConductivityWithPassiveSymmetricPart) {
  // A Hall term on the xy pair (D-120); the symmetric part is the identity.
  const Tensor3 hall{{1.0, 5.0, 0.0, -5.0, 1.0, 0.0, 0.0, 0.0, 1.0}};
  const Material material("doped silicon", PropertyModel::constant(hall),
                          PropertyModel::constant(RELATIVE_PERMITTIVITY),
                          PropertyModel::constant(RELATIVE_PERMEABILITY));

  EXPECT_EQ(material.evaluate(0.0, 300.0).conductivity.components, hall.components);
}

TEST(MaterialEvaluation, ExceptionFromAFormulaPropagatesUnchanged) {
  const Material material("muscle", PropertyModel::formula([](double, double) -> Tensor3 {
                            throw std::runtime_error("no data above 1 MHz");
                          }),
                          PropertyModel::constant(RELATIVE_PERMITTIVITY),
                          PropertyModel::constant(RELATIVE_PERMEABILITY));

  EXPECT_THAT([&material] { (void)material.evaluate(2e6, 310.15); },
              ::testing::ThrowsMessage<std::runtime_error>("no data above 1 MHz"));
}

TEST(MaterialVacuum, HasZeroConductivityAndIdentityRelativeProperties) {
  const Material vacuum = Material::vacuum("air");
  const MaterialProperties properties = vacuum.evaluate(0.0, 293.15);

  EXPECT_EQ(vacuum.name(), "air");
  EXPECT_EQ(properties.conductivity.components, Tensor3::isotropic(0.0).components);
  EXPECT_EQ(properties.relativePermittivity.components, Tensor3::isotropic(1.0).components);
  EXPECT_EQ(properties.relativePermeability.components, Tensor3::isotropic(1.0).components);
}

struct InvalidOperatingPointCase {
  std::string label;
  double frequency;
  double temperature;
  std::string expectedMessagePart;
};

// GoogleTest finds the printer by this name.
// NOLINTNEXTLINE(readability-identifier-naming)
void PrintTo(const InvalidOperatingPointCase &invalid, std::ostream *os) { *os << invalid.label; }

class MaterialInvalidOperatingPoint : public ::testing::TestWithParam<InvalidOperatingPointCase> {};

TEST_P(MaterialInvalidOperatingPoint, IsRejectedNamingMaterialAndValue) {
  const InvalidOperatingPointCase &invalid = GetParam();
  const Material material = constantMaterial("muscle");

  EXPECT_THAT(
      [&] { (void)material.evaluate(invalid.frequency, invalid.temperature); },
      Throws<InvalidArgumentError>(Property(
          &InvalidArgumentError::what, ::testing::AllOf(HasSubstr("material \"muscle\": "),
                                                        HasSubstr(invalid.expectedMessagePart)))));
}

constexpr std::string_view FREQUENCY_RULE = "frequency must be finite and at least 0 Hz, got ";
constexpr std::string_view TEMPERATURE_RULE =
    "temperature must be finite and greater than 0 K, got ";

INSTANTIATE_TEST_SUITE_P(
    Material, MaterialInvalidOperatingPoint,
    ::testing::Values(InvalidOperatingPointCase{"NegativeFrequency", -1.0, 310.15,
                                                std::string(FREQUENCY_RULE) + "-1 Hz"},
                      InvalidOperatingPointCase{"NanFrequency", NOT_A_NUMBER, 310.15,
                                                std::string(FREQUENCY_RULE) + "nan Hz"},
                      InvalidOperatingPointCase{"InfiniteFrequency", INF, 310.15,
                                                std::string(FREQUENCY_RULE) + "inf Hz"},
                      InvalidOperatingPointCase{"ZeroTemperature", 1e3, 0.0,
                                                std::string(TEMPERATURE_RULE) + "0 K"},
                      InvalidOperatingPointCase{"NegativeTemperature", 1e3, -5.0,
                                                std::string(TEMPERATURE_RULE) + "-5 K"},
                      InvalidOperatingPointCase{"NanTemperature", 1e3, NOT_A_NUMBER,
                                                std::string(TEMPERATURE_RULE) + "nan K"},
                      InvalidOperatingPointCase{"InfiniteTemperature", 1e3, INF,
                                                std::string(TEMPERATURE_RULE) + "inf K"}),
    [](const ::testing::TestParamInfo<InvalidOperatingPointCase> &paramInfo) {
      return paramInfo.param.label;
    });

PropertyModel formulaReturning(const Tensor3 &value) {
  return PropertyModel::formula(
      [value](double /*frequency*/, double /*temperature*/) { return value; });
}

struct InvalidFormulaCase {
  std::string label;
  PropertyModel conductivity;
  PropertyModel relativePermittivity;
  PropertyModel relativePermeability;
  std::vector<std::string> messageParts;
};

// GoogleTest finds the printer by this name.
// NOLINTNEXTLINE(readability-identifier-naming)
void PrintTo(const InvalidFormulaCase &invalid, std::ostream *os) { *os << invalid.label; }

class MaterialInvalidFormulaResult : public ::testing::TestWithParam<InvalidFormulaCase> {};

TEST_P(MaterialInvalidFormulaResult, IsRejectedAtEvaluationNamingMaterialPropertyAndPoint) {
  const InvalidFormulaCase &invalid = GetParam();
  const Material material("muscle", invalid.conductivity, invalid.relativePermittivity,
                          invalid.relativePermeability);

  EXPECT_THAT([&material] { (void)material.evaluate(1e3, 310.15); },
              Throws<InvalidArgumentError>(
                  Property(&InvalidArgumentError::what, containsAll(invalid.messageParts))));
}

INSTANTIATE_TEST_SUITE_P(
    Material, MaterialInvalidFormulaResult,
    ::testing::Values(
        InvalidFormulaCase{
            "IndefiniteConductivity",
            formulaReturning(INDEFINITE),
            PropertyModel::constant(RELATIVE_PERMITTIVITY),
            PropertyModel::constant(RELATIVE_PERMEABILITY),
            {"material \"muscle\": conductivity at f = 1000 Hz, T = 310.15 K is not positive "
             "semidefinite",
             "smallest eigenvalue of its symmetric part is -0.4 S/m"}},
        InvalidFormulaCase{"NonFinitePermittivity",
                           PropertyModel::constant(CONDUCTIVITY),
                           formulaReturning(diagonal(1.0, NOT_A_NUMBER, 1.0)),
                           PropertyModel::constant(RELATIVE_PERMEABILITY),
                           {"material \"muscle\": relative permittivity at f = 1000 Hz, T = "
                            "310.15 K has a non-finite component"}},
        InvalidFormulaCase{"NegativePermeability",
                           PropertyModel::constant(CONDUCTIVITY),
                           PropertyModel::constant(RELATIVE_PERMITTIVITY),
                           formulaReturning(Tensor3::isotropic(-1.0)),
                           {"material \"muscle\": relative permeability at f = 1000 Hz, T = "
                            "310.15 K is not positive definite"}}),
    [](const ::testing::TestParamInfo<InvalidFormulaCase> &paramInfo) {
      return paramInfo.param.label;
    });

// --- Tables and static values -------------------------------------------------------------

// Conductivity 0.2 S/m at 10 Hz and 0.4 S/m at 1 kHz, logarithmic.
PropertyModel conductivityTable() {
  return PropertyModel::table(ets::PropertyTable::overFrequency(
      {10.0, 1e3}, {Tensor3::isotropic(0.2), Tensor3::isotropic(0.4)}));
}

TEST(MaterialTable, InvalidEntryIsRejectedAtConstruction) {
  EXPECT_THAT(
      [] {
        (void)Material("skull",
                       PropertyModel::table(ets::PropertyTable::overFrequency(
                           {10.0, 1e3}, {Tensor3::isotropic(0.2), INDEFINITE})),
                       PropertyModel::constant(RELATIVE_PERMITTIVITY),
                       PropertyModel::constant(RELATIVE_PERMEABILITY));
      },
      Throws<InvalidArgumentError>(
          Property(&InvalidArgumentError::what,
                   HasSubstr("material \"skull\": conductivity is not positive semidefinite"))));
}

TEST(MaterialTable, InvalidStaticValueIsRejectedAtConstruction) {
  EXPECT_THAT(
      [] {
        (void)Material("skull", conductivityTable().withStatic(PropertyModel::constant(INDEFINITE)),
                       PropertyModel::constant(RELATIVE_PERMITTIVITY),
                       PropertyModel::constant(RELATIVE_PERMEABILITY));
      },
      Throws<InvalidArgumentError>(
          Property(&InvalidArgumentError::what,
                   HasSubstr("material \"skull\": conductivity is not positive semidefinite"))));
}

// A property evaluated outside its table, and the message expected.
struct OutOfRangeCase {
  std::string label;
  double frequency;
  double temperature;
  std::string expectedMessagePart;
};

// GoogleTest finds the printer by this name.
// NOLINTNEXTLINE(readability-identifier-naming)
void PrintTo(const OutOfRangeCase &outOfRange, std::ostream *os) { *os << outOfRange.label; }

class MaterialOutOfRange : public ::testing::TestWithParam<OutOfRangeCase> {};

// Conductivity tabulated over frequency, relative permeability over temperature.
Material tabulatedMaterial() {
  return {"skull", conductivityTable(), PropertyModel::constant(RELATIVE_PERMITTIVITY),
          PropertyModel::table(ets::PropertyTable::overTemperature(
              {300.0, 320.0}, {Tensor3::isotropic(1.0), Tensor3::isotropic(1.0)}))};
}

TEST_P(MaterialOutOfRange, IsRejectedNamingMaterialPropertyPointAndRange) {
  const OutOfRangeCase &outOfRange = GetParam();
  const Material material = tabulatedMaterial();

  EXPECT_THAT([&] { (void)material.evaluate(outOfRange.frequency, outOfRange.temperature); },
              Throws<InvalidArgumentError>(Property(&InvalidArgumentError::what,
                                                    HasSubstr(outOfRange.expectedMessagePart))));
}

INSTANTIATE_TEST_SUITE_P(
    Material, MaterialOutOfRange,
    ::testing::Values(
        OutOfRangeCase{"BelowTheFrequencyRange", 5.0, 310.0,
                       "material \"skull\": conductivity at f = 5 Hz, T = 310 K is out of range: "
                       "frequency must be within the table's range [10, 1000] Hz"},
        OutOfRangeCase{"AtZeroHertz", 0.0, 310.0,
                       "material \"skull\": conductivity at f = 0 Hz, T = 310 K is out of range: "
                       "frequency must be within the table's range [10, 1000] Hz; for 0 Hz, give "
                       "the property a static model with PropertyModel::withStatic"},
        OutOfRangeCase{"AboveTheTemperatureRange", 100.0, 330.0,
                       "material \"skull\": relative permeability at f = 100 Hz, T = 330 K is out "
                       "of range: temperature must be within the table's range [300, 320] K"}),
    [](const ::testing::TestParamInfo<OutOfRangeCase> &paramInfo) {
      return paramInfo.param.label;
    });

TEST(MaterialTable, StaticValueIsUsedAtZeroHertz) {
  const Material material(
      "skull", conductivityTable().withStatic(PropertyModel::constant(Tensor3::isotropic(0.0145))),
      PropertyModel::constant(RELATIVE_PERMITTIVITY),
      PropertyModel::constant(RELATIVE_PERMEABILITY));

  EXPECT_EQ(material.evaluate(0.0, 310.0).conductivity.components,
            diagonal(0.0145, 0.0145, 0.0145).components);
}

} // namespace
