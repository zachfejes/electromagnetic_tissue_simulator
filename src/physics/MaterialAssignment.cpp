#include "ets/physics/MaterialAssignment.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshScenarioCheck.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/OperatingPoint.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ets {

namespace {

// The surface regions not among `names`. Passed to the mesh-scenario check as boundaries, so
// surfaces are never reported as unused, but a material named after a surface still is reported
// as the wrong kind (D-134).
std::vector<std::string> surfacesNotNamed(const std::vector<Region> &regions,
                                          const std::vector<std::string> &names) {
  std::vector<std::string> surfaces;
  for (const Region &region : regions) {
    if (region.kind == RegionKind::Surface &&
        std::ranges::find(names, region.name) == names.end()) {
      surfaces.push_back(region.name);
    }
  }
  return surfaces;
}

// Throws InvalidArgumentError unless `temperature`, in K, is finite and greater than 0. `what`
// names the value in the message.
void requireValidTemperature(double temperature, const std::string &what) {
  if (!std::isfinite(temperature) || temperature <= 0.0) {
    throw InvalidArgumentError(std::format(
        "operating point: {} must be finite and greater than 0 K, got {} K", what, temperature));
  }
}

} // namespace

MaterialAssignment::MaterialAssignment(const TetrahedralMesh &mesh, std::vector<Material> materials)
    : regions_(mesh.regions().begin(), mesh.regions().end()), materials_(regions_.size()) {
  std::vector<std::string> materialNames;
  materialNames.reserve(materials.size());
  for (const Material &material : materials) {
    if (std::ranges::find(materialNames, material.name()) != materialNames.end()) {
      throw InvalidArgumentError("MaterialAssignment: material \"" + material.name() +
                                 "\" is listed more than once");
    }
    materialNames.push_back(material.name());
  }
  checkMeshAgainstScenario(mesh, materialNames, surfacesNotNamed(regions_, materialNames));
  for (Material &material : materials) {
    const auto region = std::ranges::find(regions_, material.name(), &Region::name);
    materials_.at(static_cast<std::size_t>(region - regions_.begin())) = std::move(material);
  }
}

std::vector<std::optional<MaterialProperties>>
MaterialAssignment::evaluate(const OperatingPoint &point) const {
  if (!std::isfinite(point.frequency) || point.frequency < 0.0) {
    throw InvalidArgumentError(std::format(
        "operating point: frequency must be finite and at least 0 Hz, got {} Hz", point.frequency));
  }
  requireValidTemperature(point.temperature, "temperature");
  for (const auto &[name, temperature] : point.regionTemperatures) {
    const auto region = std::ranges::find(regions_, name, &Region::name);
    if (region == regions_.end() || region->kind != RegionKind::Volume) {
      throw InvalidArgumentError("operating point: temperature given for \"" + name +
                                 "\", which is not a volume region of the mesh");
    }
    requireValidTemperature(temperature, std::format("temperature of region \"{}\"", name));
  }
  std::vector<std::optional<MaterialProperties>> properties(regions_.size());
  for (std::size_t region = 0; region < regions_.size(); ++region) {
    const std::optional<Material> &material = materials_[region];
    if (material.has_value()) {
      const auto own = point.regionTemperatures.find(regions_[region].name);
      const double temperature =
          own == point.regionTemperatures.end() ? point.temperature : own->second;
      properties[region] = material->evaluate(point.frequency, temperature);
    }
  }
  return properties;
}

std::span<const Region> MaterialAssignment::regions() const noexcept { return regions_; }

} // namespace ets
