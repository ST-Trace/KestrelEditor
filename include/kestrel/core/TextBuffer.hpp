#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "kestrel/core/Utf8.hpp"

namespace Kestrel::Core {

/// Minimal line-oriented text buffer.
///
/// A rope / piece table replaces this once the document model needs incremental
/// edits; every other layer only sees line access, so the swap stays local.
class TextBuffer {
public:
    TextBuffer();

    [[nodiscard]] auto Lines() const noexcept -> const std::vector<std::string>& {
        return _lines;
    }
    [[nodiscard]] auto LineCount() const noexcept -> std::size_t { return _lines.size(); }

    [[nodiscard]] auto Line(std::size_t row) -> std::string&;
    [[nodiscard]] auto Line(std::size_t row) const -> const std::string&;

    /// Length of a row in codepoints, which is what the cursor counts.
    [[nodiscard]] auto ColumnCount(std::size_t row) const noexcept -> std::size_t;

    void InsertLine(std::size_t index, std::string text);
    void EraseLine(std::size_t index);

    void SetText(std::string_view text);
    [[nodiscard]] auto ToText() const -> std::string;

    [[nodiscard]] auto Modified() const noexcept -> bool { return _modified; }
    void MarkClean() noexcept { _modified = false; }
    void MarkDirty() noexcept { _modified = true; }

private:
    std::vector<std::string> _lines;
    bool _modified{false};
};

} // namespace Kestrel::Core
