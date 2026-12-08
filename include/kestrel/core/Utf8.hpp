#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace Kestrel::Core {

/// UTF-8 helpers shared by the buffer, the session and the front-end.
///
/// Everything here is tolerant of malformed input: an invalid sequence counts
/// as one codepoint so cursor arithmetic can never walk off a line.

[[nodiscard]] auto CodepointCount(std::string_view text) noexcept -> std::size_t;

/// Byte length of the codepoint starting at `byteOffset` (0 at end of text).
[[nodiscard]] auto CodepointLength(std::string_view text, std::size_t byteOffset) noexcept
    -> std::size_t;

/// Byte offset of the codepoint at `index`, clamped to text.size().
[[nodiscard]] auto ByteOffsetAt(std::string_view text, std::size_t index) noexcept -> std::size_t;

/// Decode the single codepoint starting at `byteOffset`; U+FFFD for malformed
/// input and 0 past the end.
[[nodiscard]] auto CodepointAt(std::string_view text, std::size_t byteOffset) noexcept -> char32_t;

[[nodiscard]] auto DecodeUtf8(std::string_view text) -> std::u32string;

void AppendUtf8(std::string& target, char32_t codepoint);

/// Drop the last codepoint (used by the command line backspace).
void RemoveLastCodepoint(std::string& text);

} // namespace Kestrel::Core
