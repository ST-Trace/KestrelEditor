#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace kestrel::core {

/// Minimal line-oriented text buffer.
///
/// A rope / piece table will replace this once the document model needs
/// incremental edits; every other layer only sees line access, so the swap
/// stays local to this class.
class buffer {
public:
    buffer();

    [[nodiscard]] auto lines() const noexcept -> const std::vector<std::string>& { return m_lines; }
    [[nodiscard]] auto line_count() const noexcept -> std::size_t { return m_lines.size(); }
    [[nodiscard]] auto line_length(std::size_t row) const noexcept -> std::size_t;

    [[nodiscard]] auto line_at(std::size_t row) -> std::string&;
    [[nodiscard]] auto line_at(std::size_t row) const -> const std::string&;

    void insert_line(std::size_t index, std::string text);
    void erase_line(std::size_t index);

    void set_text(std::string_view text);
    [[nodiscard]] auto text() const -> std::string;

    [[nodiscard]] auto modified() const noexcept -> bool { return m_dirty; }
    void mark_clean() noexcept { m_dirty = false; }
    void mark_dirty() noexcept { m_dirty = true; }

private:
    std::vector<std::string> m_lines;
    bool m_dirty{false};
};

} // namespace kestrel::core
