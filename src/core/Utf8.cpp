#include "kestrel/core/Utf8.hpp"

namespace Kestrel::Core {

namespace {

constexpr char32_t kReplacement = 0xFFFD;

[[nodiscard]] constexpr auto IsContinuation(unsigned char byte) noexcept -> bool {
    return (byte & 0xC0U) == 0x80U;
}

} // namespace

auto CodepointCount(std::string_view text) noexcept -> std::size_t {
    std::size_t count = 0;
    for (const char character : text) {
        if (!IsContinuation(static_cast<unsigned char>(character))) {
            ++count;
        }
    }
    return count;
}

auto CodepointLength(std::string_view text, std::size_t byteOffset) noexcept -> std::size_t {
    if (byteOffset >= text.size()) {
        return 0;
    }

    const auto lead = static_cast<unsigned char>(text[byteOffset]);
    std::size_t length = 1;
    if ((lead & 0xE0U) == 0xC0U) {
        length = 2;
    } else if ((lead & 0xF0U) == 0xE0U) {
        length = 3;
    } else if ((lead & 0xF8U) == 0xF0U) {
        length = 4;
    }

    if (byteOffset + length > text.size()) {
        return text.size() - byteOffset;
    }
    for (std::size_t index = 1; index < length; ++index) {
        if (!IsContinuation(static_cast<unsigned char>(text[byteOffset + index]))) {
            return index;
        }
    }
    return length;
}

auto ByteOffsetAt(std::string_view text, std::size_t index) noexcept -> std::size_t {
    std::size_t offset = 0;
    std::size_t seen = 0;
    while (offset < text.size() && seen < index) {
        offset += CodepointLength(text, offset);
        ++seen;
    }
    return offset;
}

auto CodepointAt(std::string_view text, std::size_t byteOffset) noexcept -> char32_t {
    if (byteOffset >= text.size()) {
        return 0;
    }

    const auto length = CodepointLength(text, byteOffset);
    const auto lead = static_cast<unsigned char>(text[byteOffset]);

    if (length == 1) {
        return (lead < 0x80U) ? static_cast<char32_t>(lead) : kReplacement;
    }

    char32_t codepoint = static_cast<char32_t>(lead & (0x7FU >> length));
    for (std::size_t index = 1; index < length; ++index) {
        codepoint = static_cast<char32_t>(
            (codepoint << 6) | (static_cast<unsigned char>(text[byteOffset + index]) & 0x3FU));
    }
    return codepoint;
}

auto DecodeUtf8(std::string_view text) -> std::u32string {
    std::u32string result;
    result.reserve(CodepointCount(text));

    std::size_t offset = 0;
    while (offset < text.size()) {
        result.push_back(CodepointAt(text, offset));
        offset += CodepointLength(text, offset);
    }
    return result;
}

void AppendUtf8(std::string& target, char32_t codepoint) {
    if (codepoint <= 0x7FU) {
        target.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FFU) {
        target.push_back(static_cast<char>(0xC0U | (codepoint >> 6)));
        target.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else if (codepoint <= 0xFFFFU) {
        target.push_back(static_cast<char>(0xE0U | (codepoint >> 12)));
        target.push_back(static_cast<char>(0x80U | ((codepoint >> 6) & 0x3FU)));
        target.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else {
        target.push_back(static_cast<char>(0xF0U | (codepoint >> 18)));
        target.push_back(static_cast<char>(0x80U | ((codepoint >> 12) & 0x3FU)));
        target.push_back(static_cast<char>(0x80U | ((codepoint >> 6) & 0x3FU)));
        target.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    }
}

void RemoveLastCodepoint(std::string& text) {
    while (!text.empty() && IsContinuation(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    if (!text.empty()) {
        text.pop_back();
    }
}

} // namespace Kestrel::Core
