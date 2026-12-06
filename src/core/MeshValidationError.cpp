#include "ets/core/MeshValidationError.hpp"

#include "ets/core/Error.hpp"
#include "ets/core/FileLocation.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace ets {

MeshValidationError::MeshValidationError(Reason reason, Item item, std::size_t index,
                                         const std::string &message)
    : Error(message), reason_(reason), item_(item), index_(index) {}

MeshValidationError::MeshValidationError(Reason reason, Item item, std::size_t index,
                                         const std::string &message, FileLocation location)
    : Error(message), reason_(reason), item_(item), index_(index), location_(std::move(location)) {}

MeshValidationError::Reason MeshValidationError::reason() const noexcept { return reason_; }

MeshValidationError::Item MeshValidationError::item() const noexcept { return item_; }

std::size_t MeshValidationError::index() const noexcept { return index_; }

const std::optional<FileLocation> &MeshValidationError::fileLocation() const noexcept {
  return location_;
}

} // namespace ets
