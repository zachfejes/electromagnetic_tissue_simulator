#include "ets/core/MeshScenarioCheck.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/ScenarioMismatchError.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ets {

namespace {

void requireNoDuplicates(std::span<const std::string> materialNames,
                         std::span<const std::string> boundaryNames) {
  std::set<std::string_view> seen;
  for (const std::span<const std::string> names : {materialNames, boundaryNames}) {
    for (const std::string &name : names) {
      if (!seen.insert(name).second) {
        throw InvalidArgumentError("checkMeshAgainstScenario: \"" + name +
                                   "\" is listed more than once in the scenario");
      }
    }
  }
}

bool equalIgnoringCase(std::string_view first, std::string_view second) {
  return std::ranges::equal(first, second, [](char left, char right) {
    return std::tolower(static_cast<unsigned char>(left)) ==
           std::tolower(static_cast<unsigned char>(right));
  });
}

std::string quotedList(const std::vector<std::string> &names) {
  std::string text;
  for (const std::string &name : names) {
    text += (text.empty() ? "\"" : ", \"") + name + "\"";
  }
  return text;
}

// Finds each name among the regions, recording it as used, missing or of the
// wrong kind.
class NameMatcher {
public:
  explicit NameMatcher(const TetrahedralMesh &mesh)
      : mesh_(&mesh), used_(mesh.regions().size(), false) {}

  void match(std::span<const std::string> names, RegionKind expectedKind,
             std::vector<std::string> &missing) {
    for (const std::string &name : names) {
      const std::optional<RegionIndex> region = mesh_->findRegion(name);
      if (!region.has_value()) {
        missing.push_back(name);
        missingText_.push_back(withSuggestion(name));
        continue;
      }
      used_[*region] = true;
      if (mesh_->regions()[*region].kind != expectedKind) {
        mismatches_.wrongKind.push_back(name);
        wrongKindText_.push_back("\"" + name + "\" is " +
                                 (expectedKind == RegionKind::Volume
                                      ? "a surface region, not a volume"
                                      : "a volume region, not a surface"));
      }
    }
  }

  ScenarioMismatchError::Mismatches &mismatches() { return mismatches_; }

  [[nodiscard]] std::vector<std::string> unusedRegions() const {
    std::vector<std::string> unused;
    for (std::size_t region = 0; region < used_.size(); ++region) {
      if (!used_[region]) {
        unused.push_back(mesh_->regions()[region].name);
      }
    }
    return unused;
  }

  [[nodiscard]] const std::vector<std::string> &wrongKindText() const { return wrongKindText_; }

  // The described missing names, materials first, then boundaries.
  [[nodiscard]] std::span<const std::string> missingText(std::size_t first,
                                                         std::size_t count) const {
    return std::span(missingText_).subspan(first, count);
  }

private:
  // The name, quoted, with a region whose name differs only in case (D-96).
  [[nodiscard]] std::string withSuggestion(const std::string &name) const {
    const auto similar = std::ranges::find_if(mesh_->regions(), [&name](const Region &region) {
      return equalIgnoringCase(region.name, name);
    });
    if (similar == mesh_->regions().end()) {
      return "\"" + name + "\"";
    }
    return "\"" + name + "\" (did you mean \"" + similar->name + "\"?)";
  }

  const TetrahedralMesh *mesh_;
  std::vector<bool> used_;
  ScenarioMismatchError::Mismatches mismatches_;
  std::vector<std::string> missingText_;
  std::vector<std::string> wrongKindText_;
};

std::string joined(std::span<const std::string> parts) {
  std::string text;
  for (const std::string &part : parts) {
    text += (text.empty() ? "" : ", ") + part;
  }
  return text;
}

} // namespace

void checkMeshAgainstScenario(const TetrahedralMesh &mesh,
                              std::span<const std::string> materialNames,
                              std::span<const std::string> boundaryNames) {
  requireNoDuplicates(materialNames, boundaryNames);

  NameMatcher matcher(mesh);
  ScenarioMismatchError::Mismatches &mismatches = matcher.mismatches();
  matcher.match(materialNames, RegionKind::Volume, mismatches.missingMaterials);
  matcher.match(boundaryNames, RegionKind::Surface, mismatches.missingBoundaries);
  mismatches.unusedRegions = matcher.unusedRegions();

  const std::size_t missingMaterialCount = mismatches.missingMaterials.size();
  const std::size_t missingBoundaryCount = mismatches.missingBoundaries.size();
  std::vector<std::string> lines;
  if (missingMaterialCount > 0) {
    lines.push_back("missing materials: " + joined(matcher.missingText(0, missingMaterialCount)));
  }
  if (missingBoundaryCount > 0) {
    lines.push_back("missing boundaries: " +
                    joined(matcher.missingText(missingMaterialCount, missingBoundaryCount)));
  }
  if (!matcher.wrongKindText().empty()) {
    lines.push_back("wrong kind: " + joined(matcher.wrongKindText()));
  }
  if (!mismatches.unusedRegions.empty()) {
    lines.push_back("unused regions: " + quotedList(mismatches.unusedRegions));
  }
  if (lines.empty()) {
    return;
  }
  std::string message = "the mesh and the scenario don't match:";
  for (const std::string &line : lines) {
    message += "\n  " + line;
  }
  throw ScenarioMismatchError(std::move(mismatches), message);
}

} // namespace ets
