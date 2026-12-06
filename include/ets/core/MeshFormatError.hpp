#pragma once

/// @file
/// @brief The error thrown for a malformed mesh file.

#include "ets/core/Error.hpp"
#include "ets/core/FileLocation.hpp"

#include <string>

namespace ets {

/// @brief Thrown when a mesh file is malformed or uses an unsupported feature (D-58).
///
/// The message starts with the location, for example `mesh.msh, line 12: …`.
class MeshFormatError : public Error {
public:
  /// @brief Creates the error.
  /// @param location Where in the file the problem is.
  /// @param problem What is wrong.
  MeshFormatError(FileLocation location, const std::string &problem);

  /// @return Where in the file the problem is.
  [[nodiscard]] const FileLocation &fileLocation() const noexcept;

private:
  FileLocation location_;
};

} // namespace ets
