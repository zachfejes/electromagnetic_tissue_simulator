#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/PhysicalConstants.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>

namespace {

using ets::MaterialProperties;
using ets::Tensor3;

TEST(PhysicalConstants, AreTheCodata2022Values) {
  EXPECT_EQ(ets::VACUUM_PERMITTIVITY, 8.8541878188e-12);
  EXPECT_EQ(ets::VACUUM_PERMEABILITY, 1.25663706127e-6);
}

// An anisotropic, non-symmetric tensor, so every component is checked.
const Tensor3 SAMPLE{{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}};

std::array<double, 9> scaled(const Tensor3 &tensor, double factor) {
  std::array<double, 9> result{};
  for (std::size_t k = 0; k < result.size(); ++k) {
    result.at(k) = factor * tensor.components.at(k);
  }
  return result;
}

TEST(MaterialPropertiesAbsolute, PermittivityIsVacuumPermittivityTimesRelative) {
  const MaterialProperties properties{Tensor3::isotropic(0.0), SAMPLE, Tensor3::isotropic(1.0)};

  EXPECT_EQ(properties.permittivity().components, scaled(SAMPLE, ets::VACUUM_PERMITTIVITY));
}

TEST(MaterialPropertiesAbsolute, PermeabilityIsVacuumPermeabilityTimesRelative) {
  const MaterialProperties properties{Tensor3::isotropic(0.0), Tensor3::isotropic(1.0), SAMPLE};

  EXPECT_EQ(properties.permeability().components, scaled(SAMPLE, ets::VACUUM_PERMEABILITY));
}

} // namespace
