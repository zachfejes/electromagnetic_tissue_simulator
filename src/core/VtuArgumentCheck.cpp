#include "VtuArgumentCheck.hpp"

#include "DoubleText.hpp"
#include "NameText.hpp"
#include "ets/core/FieldLocation.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ets::detail {
namespace {

/// Throws InvalidArgumentError naming one member of one field, such as `fields[2].name`.
[[noreturn]] void rejectField(std::size_t index, const std::string &member,
                              const std::string &problem) {
  throw InvalidArgumentError("fields[" + std::to_string(index) + "]." + member + ": " + problem);
}

/// Checks a field's name: not empty, valid UTF-8 without control characters, not
/// `region`, and not used by an earlier field (D-104). `firstUses` maps each name seen
/// so far to the index of the field that used it first.
void checkFieldName(std::size_t index, const VtuField &field,
                    std::map<std::string_view, std::size_t> &firstUses) {
  if (field.name.empty()) {
    rejectField(index, "name", "must not be empty");
  }
  if (const std::optional<NameTextProblem> problem = findNameTextProblem(field.name)) {
    rejectField(index, "name", "\"" + escapedName(field.name) + "\" " + problem->description);
  }
  if (field.name == VTU_REGION_ARRAY_NAME) {
    rejectField(index, "name", "\"region\" is reserved for the region index array");
  }
  if (const auto [earlier, added] = firstUses.emplace(field.name, index); !added) {
    rejectField(index, "name",
                "\"" + field.name + "\" is already used by fields[" +
                    std::to_string(earlier->second) + "]");
  }
}

/// Checks a field's component count, its value count against the mesh (D-67), and that
/// every value is finite (D-105), in that order.
void checkFieldValues(std::size_t index, const VtuField &field, const TetrahedralMesh &mesh) {
  if (field.components != 1 && field.components != 3) {
    rejectField(index, "components", "must be 1 or 3, not " + std::to_string(field.components));
  }
  const bool atPoints = field.location == FieldLocation::Point;
  const std::size_t items = atPoints ? mesh.nodes().size() : mesh.tetrahedra().size();
  const auto components = static_cast<std::size_t>(field.components);
  if (field.values.size() != items * components) {
    rejectField(index, "values",
                "has " + std::to_string(field.values.size()) + " values, but " +
                    std::to_string(items) + (atPoints ? " nodes" : " tetrahedra") + " with " +
                    std::to_string(components) + (components == 1 ? " component" : " components") +
                    " need " + std::to_string(items * components));
  }
  for (std::size_t value = 0; value < field.values.size(); ++value) {
    if (!std::isfinite(field.values[value])) {
      rejectField(index, "values[" + std::to_string(value) + "]",
                  "must be finite, not " + shortestText(field.values[value]));
    }
  }
}

/// Checks every field in list order, reporting the first problem (D-109).
void checkFields(std::span<const VtuField> fields, const TetrahedralMesh &mesh) {
  std::map<std::string_view, std::size_t> firstUses;
  for (std::size_t index = 0; index < fields.size(); ++index) {
    checkFieldName(index, fields[index], firstUses);
    checkFieldValues(index, fields[index], mesh);
  }
}

} // namespace

void checkVtuArguments(const std::filesystem::path &path, const TetrahedralMesh &mesh,
                       std::span<const VtuField> fields, VtuEncoding encoding) {
  if (path.extension() != ".vtu") {
    throw InvalidArgumentError("path \"" + path.string() + R"(": must end in ".vtu")");
  }
  if (encoding == VtuEncoding::Binary) {
    throw InvalidArgumentError("encoding: binary .vtu output is not supported yet");
  }
  checkFields(fields, mesh);
}

} // namespace ets::detail
