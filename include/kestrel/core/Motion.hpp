#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Kestrel::Core {

/// Character classes Vim uses to decide where a word boundary is.
enum class CharClass : std::uint8_t { Whitespace, Word, Punctuation };

[[nodiscard]] auto ClassifyCodepoint(char32_t codepoint, bool bigWord) -> CharClass;

/// Column of the next word start (Vim's `w`, or `W` when `bigWord`).
/// A line of length N returns N when there is no further word.
[[nodiscard]] auto NextWordStart(std::string_view line, std::size_t column, bool bigWord)
    -> std::size_t;

/// Column of the previous word start (Vim's `b` / `B`).
[[nodiscard]] auto PreviousWordStart(std::string_view line, std::size_t column, bool bigWord)
    -> std::size_t;

/// Column of the last character of the current or next word (`e` / `E`).
[[nodiscard]] auto WordEnd(std::string_view line, std::size_t column, bool bigWord)
    -> std::size_t;

/// Column of the first non-blank character (`^`).
[[nodiscard]] auto FirstNonBlank(std::string_view line) -> std::size_t;

} // namespace Kestrel::Core
