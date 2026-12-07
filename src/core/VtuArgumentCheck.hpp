#pragma once

// Internal: the argument checks of writeVtu (D-104 to D-110).

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <filesystem>
#include <span>
#include <string_view>

namespace ets::detail {

/// The cell array holding each tetrahedron's volume region number; no field may use it (D-103).
inline constexpr std::string_view VTU_REGION_ARRAY_NAME = "region";

/// Checks every argument of writeVtu, in order: the path's extension, the encoding, then
/// each field in list order (its name, component count, value count, then values; D-109).
/// @throws InvalidArgumentError for the first problem, naming the argument.
void checkVtuArguments(const std::filesystem::path &path, const TetrahedralMesh &mesh,
                       std::span<const VtuField> fields, VtuEncoding encoding);

} // namespace ets::detail
