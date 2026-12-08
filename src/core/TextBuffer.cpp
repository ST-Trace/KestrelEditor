#include "kestrel/core/TextBuffer.hpp"

namespace Kestrel::Core {

TextBuffer::TextBuffer()
    : _lines{std::string{}} {}

auto TextBuffer::Line(std::size_t row) -> std::string& {
    return _lines[row];
}

auto TextBuffer::Line(std::size_t row) const -> const std::string& {
    return _lines[row];
}

auto TextBuffer::ColumnCount(std::size_t row) const noexcept -> std::size_t {
    if (row >= _lines.size()) {
        return 0;
    }
    return CodepointCount(_lines[row]);
}

void TextBuffer::InsertLine(std::size_t index, std::string text) {
    if (index > _lines.size()) {
        index = _lines.size();
    }
    _lines.insert(_lines.begin() + static_cast<std::ptrdiff_t>(index), std::move(text));
    _modified = true;
}

void TextBuffer::EraseLine(std::size_t index) {
    if (_lines.size() <= 1U || index >= _lines.size()) {
        return;
    }
    _lines.erase(_lines.begin() + static_cast<std::ptrdiff_t>(index));
    _modified = true;
}

void TextBuffer::SetText(std::string_view text) {
    _lines.clear();

    std::size_t start = 0;
    for (;;) {
        const auto newline = text.find('\n', start);
        const auto end = (newline == std::string_view::npos) ? text.size() : newline;

        std::string line{text.substr(start, end - start)};
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        _lines.push_back(std::move(line));

        if (newline == std::string_view::npos) {
            break;
        }
        start = newline + 1;
    }

    // An empty document is still one (empty) line.
    if (_lines.empty()) {
        _lines.emplace_back();
    }

    _modified = false;
}

auto TextBuffer::ToText() const -> std::string {
    std::string result;
    for (std::size_t row = 0; row < _lines.size(); ++row) {
        result += _lines[row];
        if (row + 1U < _lines.size()) {
            result += '\n';
        }
    }
    return result;
}

} // namespace Kestrel::Core
