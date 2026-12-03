#include "ets/core/MeshValidationError.hpp"

#include "ets/core/Error.hpp"

#include <cstddef>
#include <string>

namespace ets {

MeshValidationError::MeshValidationError(Reason reason, Item item, std::size_t index,
                                         const std::string &message)
    : Error(message), reason_(reason), item_(item), index_(index) {}

MeshValidationError::Reason MeshValidationError::reason() const noexcept { return reason_; }

MeshValidationError::Item MeshValidationError::item() const noexcept { return item_; }

std::size_t MeshValidationError::index() const noexcept { return index_; }

} // namespace ets
