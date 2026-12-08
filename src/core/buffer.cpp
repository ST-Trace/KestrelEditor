#include "kestrel/core/buffer.hpp"

#include <algorithm>

namespace kestrel::core {

buffer::buffer()
    : m_lines{std::string{}} {}

auto buffer::line_length(std::size_t row) const noexcept -> std::size_t {
    if (row >= m_lines.size()) {
        return 0;
    }
    return m_lines[row].size();
}

auto buffer::line_at(std::size_t row) -> std::string& {
    return m_lines[row];
}

auto buffer::line_at(std::size_t row) const -> const std::string& {
    return m_lines[row];
}

void buffer::insert_line(std::size_t index, std::string text) {
    if (index > m_lines.size()) {
        index = m_lines.size();
    }
    m_lines.insert(m_lines.begin() + static_cast<std::ptrdiff_t>(index), std::move(text));
    m_dirty = true;
}

void buffer::erase_line(std::size_t index) {
    if (m_lines.size() <= 1U || index >= m_lines.size()) {
        return;
    }
    m_lines.erase(m_lines.begin() + static_cast<std::ptrdiff_t>(index));
    m_dirty = true;
}

void buffer::set_text(std::string_view text) {
    m_lines.clear();
    m_lines.emplace_back();

    std::size_t start = 0;
    while (start <= text.size()) {
        const auto newline = text.find('\n', start);
        const auto end = (newline == std::string_view::npos) ? text.size() : newline;
        auto line = std::string{text.substr(start, end - start)};
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        m_lines.push_back(std::move(line));
        if (newline == std::string_view::npos) {
            break;
        }
        start = newline + 1;
    }

    // A trailing newline produces one empty line too many.
    if (m_lines.size() > 1U && m_lines.front().empty()) {
        m_lines.erase(m_lines.begin());
    }
    m_dirty = false;
}

auto buffer::text() const -> std::string {
    std::string result;
    for (std::size_t row = 0; row < m_lines.size(); ++row) {
        result += m_lines[row];
        if (row + 1U < m_lines.size()) {
            result += '\n';
        }
    }
    return result;
}

} // namespace kestrel::core
