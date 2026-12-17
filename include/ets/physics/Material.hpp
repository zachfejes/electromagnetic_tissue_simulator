#pragma once

/// @file
/// @brief A named material with frequency- and temperature-dependent properties.

#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/PropertyModel.hpp"

#include <string>

namespace ets {

/// @brief A named, linear material (D-119 to D-126).
///
/// Each of its three properties, conductivity @f$ \sigma @f$ (S/m), relative permittivity
/// @f$ \varepsilon_r @f$ and relative permeability @f$ \mu_r @f$, is a `PropertyModel`. Every
/// value a model gives must be finite, and its symmetric part
/// @f$ \tfrac{1}{2}(T + T^{\mathsf T}) @f$ must be positive semidefinite for @f$ \sigma @f$ and
/// positive definite for @f$ \varepsilon_r @f$ and @f$ \mu_r @f$ (D-121): a passive material
/// cannot generate energy, since the dissipated power density
/// @f$ \mathbf{E} \cdot \sigma \mathbf{E} @f$ and the stored energies depend only on the
/// symmetric part. Non-symmetric tensors are accepted (D-120).
///
/// A material's name is the name of the mesh volume regions it fills (D-35).
class Material {
public:
  /// @brief A material with a model for each property.
  /// @param name The material's name; must not be empty.
  /// @param conductivity Conductivity @f$ \sigma @f$, in S/m.
  /// @param relativePermittivity Relative permittivity @f$ \varepsilon_r @f$ (dimensionless).
  /// @param relativePermeability Relative permeability @f$ \mu_r @f$ (dimensionless).
  /// @throws InvalidArgumentError if the name is empty, or if a value known at construction (a
  /// constant, a table entry or a static model's) breaks the rules above. The message names the
  /// material and the property and, for an invalid tensor, gives the smallest eigenvalue of its
  /// symmetric part.
  Material(std::string name, PropertyModel conductivity, PropertyModel relativePermittivity,
           PropertyModel relativePermeability);

  /// @brief Vacuum: @f$ \sigma = 0 @f$ and @f$ \varepsilon_r = \mu_r = I @f$, for the air box
  /// (D-34) or any non-conducting, non-magnetic region.
  /// @param name The material's name; must not be empty.
  /// @return The material.
  /// @throws InvalidArgumentError if the name is empty.
  static Material vacuum(std::string name);

  /// @brief The material's name.
  /// @return The name given at construction.
  [[nodiscard]] const std::string &name() const noexcept;

  /// @brief The material's properties at a frequency and temperature.
  /// @param frequency Frequency, in Hz: finite and at least 0 (0 for statics).
  /// @param temperature Temperature, in K: finite and greater than 0.
  /// @return The three properties, each checked against the rules above.
  /// @throws InvalidArgumentError if the frequency or temperature is out of range, if it is
  /// outside a property's table (the message gives the table's range), or if an evaluated
  /// value breaks the rules; the message names the material, the property, and the frequency
  /// and temperature. An exception thrown by a formula propagates unchanged.
  [[nodiscard]] MaterialProperties evaluate(double frequency, double temperature) const;

private:
  std::string name_;
  PropertyModel conductivity_;
  PropertyModel relativePermittivity_;
  PropertyModel relativePermeability_;
};

} // namespace ets
