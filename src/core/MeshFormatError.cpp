#include "ets/core/MeshFormatError.hpp"

#include "ets/core/Error.hpp"
#include "ets/core/FileLocation.hpp"

#include <string>
#include <utility>

namespace ets {

MeshFormatError::MeshFormatError(FileLocation location, const std::string &problem)
    : Error(problem), location_(std::move(location)) {}

const FileLocation &MeshFormatError::fileLocation() const noexcept { return location_; }

} // namespace ets
