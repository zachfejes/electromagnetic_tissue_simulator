#pragma once

// Checks on the text of a name (a region name, later a field name) that must
// be safe to write into a UTF-8 XML file such as `.vtu` (D-100). Internal to
// ets::core.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ets::detail {

/// The first problem in a name's text, if any.
struct NameTextProblem {
  /// What is wrong.
  enum class Kind : std::uint8_t {
    InvalidUtf8,      ///< A byte sequence that isn't valid UTF-8 (RFC 3629).
    ControlCharacter, ///< A control character: U+0000 to U+001F or U+007F to U+009F.
  };
  Kind kind;
  /// A description naming the offending byte offset, counting from 0, such as
  /// "is not valid UTF-8 at byte 2".
  std::string description;
};

/// Returns the first invalid UTF-8 sequence in the text or, if the text is
/// valid UTF-8, its first control character; nothing if the text is fine.
std::optional<NameTextProblem> findNameTextProblem(std::string_view text);

/// The text with each control character and each byte of an invalid UTF-8
/// sequence written as `\xNN`, so it can be quoted in a message.
std::string escapedName(std::string_view text);

} // namespace ets::detail
