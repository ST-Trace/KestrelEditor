#include "kestrel/core/session.hpp"

#include "kestrel/async/file.hpp"

#include <algorithm>
#include <format>
#include <system_error>

namespace kestrel::core {

namespace {

auto file_label(const std::filesystem::path& file) -> std::string {
    if (file.empty()) {
        return "[No Name]";
    }
    return file.filename().string();
}

} // namespace

session::session(async::runtime& runtime, std::filesystem::path file)
    : m_runtime(runtime),
      m_file(std::move(file)) {}

void session::set_view_sink(view_sink sink) {
    m_view_sink = std::move(sink);
}

void session::set_quit_handler(quit_handler handler) {
    m_quit_handler = std::move(handler);
}

auto session::open() -> asio::awaitable<void> {
    if (m_file.empty()) {
        m_status = "no file to open";
        publish();
        co_return;
    }

    try {
        auto contents = co_await async::read_text_file(m_file.string());
        m_buffer.set_text(contents);
        m_cursor = {};
        m_status = std::format("loaded {}", m_file.filename().string());
    } catch (const std::system_error& error) {
        m_status = std::format("open failed: {}", error.what());
    }

    publish();
}

auto session::save() -> asio::awaitable<void> {
    if (m_file.empty()) {
        m_status = "no file name, save is a no-op";
        publish();
        co_return;
    }

    try {
        co_await async::write_text_file(m_file.string(), m_buffer.text());
        m_buffer.mark_clean();
        m_status = std::format("wrote {}", m_file.filename().string());
    } catch (const std::system_error& error) {
        m_status = std::format("save failed: {}", error.what());
    }

    publish();
}

void session::dispatch(const input_event& event) {
    if (event.kind == key::quit) {
        if (m_quit_handler) {
            m_quit_handler();
        }
        return;
    }
    if (event.kind == key::save) {
        spawn_save();
        return;
    }

    switch (m_mode) {
        case mode::normal:
            handle_normal(event);
            break;
        case mode::insert:
            handle_insert(event);
            break;
        case mode::command:
            break;
    }

    publish();
}

void session::handle_normal(const input_event& event) {
    switch (event.kind) {
        case key::character:
            switch (static_cast<char>(event.character)) {
                case 'i':
                    set_mode(mode::insert);
                    break;
                case 'h':
                    move_cursor(0, -1);
                    break;
                case 'j':
                    move_cursor(1, 0);
                    break;
                case 'k':
                    move_cursor(-1, 0);
                    break;
                case 'l':
                    move_cursor(0, 1);
                    break;
                case 'w':
                    spawn_save();
                    break;
                case 'q':
                    if (m_quit_handler) {
                        m_quit_handler();
                    }
                    break;
                default:
                    break;
            }
            break;

        case key::arrow_up:
            move_cursor(-1, 0);
            break;
        case key::arrow_down:
            move_cursor(1, 0);
            break;
        case key::arrow_left:
            move_cursor(0, -1);
            break;
        case key::arrow_right:
            move_cursor(0, 1);
            break;
        case key::home:
            m_cursor.column = 0;
            break;
        case key::end:
            m_cursor.column = m_buffer.line_length(m_cursor.row);
            break;
        default:
            break;
    }
}

void session::handle_insert(const input_event& event) {
    switch (event.kind) {
        case key::escape:
            set_mode(mode::normal);
            if (m_cursor.column > 0) {
                --m_cursor.column;
            }
            break;
        case key::character:
            insert_character(event.character);
            break;
        case key::enter:
            insert_newline();
            break;
        case key::backspace:
            backspace();
            break;
        case key::delete_forward:
            delete_forward();
            break;
        case key::tab:
            insert_text("    ");
            break;
        case key::arrow_up:
            move_cursor(-1, 0);
            break;
        case key::arrow_down:
            move_cursor(1, 0);
            break;
        case key::arrow_left:
            move_cursor(0, -1);
            break;
        case key::arrow_right:
            move_cursor(0, 1);
            break;
        default:
            break;
    }
}

void session::insert_character(char32_t character) {
    // The buffer is byte oriented for now: anything above ASCII needs the
    // UTF-8 layer that lands together with the rope.
    if (character > 0x7F) {
        m_status = "non-ASCII input not wired up yet";
        return;
    }

    auto& line = m_buffer.line_at(m_cursor.row);
    line.insert(line.begin() + static_cast<std::ptrdiff_t>(m_cursor.column),
                static_cast<char>(character));
    ++m_cursor.column;
    m_buffer.mark_dirty();
}

void session::insert_newline() {
    auto& line = m_buffer.line_at(m_cursor.row);
    auto tail = line.substr(m_cursor.column);
    line.erase(m_cursor.column);
    m_buffer.insert_line(m_cursor.row + 1U, std::move(tail));
    ++m_cursor.row;
    m_cursor.column = 0;
}

void session::backspace() {
    if (m_cursor.column > 0) {
        auto& line = m_buffer.line_at(m_cursor.row);
        line.erase(line.begin() + static_cast<std::ptrdiff_t>(m_cursor.column) - 1);
        --m_cursor.column;
        m_buffer.mark_dirty();
        return;
    }

    if (m_cursor.row == 0) {
        return;
    }

    const auto previous_length = m_buffer.line_length(m_cursor.row - 1U);
    auto tail = std::move(m_buffer.line_at(m_cursor.row));
    m_buffer.line_at(m_cursor.row - 1U) += tail;
    m_buffer.erase_line(m_cursor.row);
    --m_cursor.row;
    m_cursor.column = previous_length;
}

void session::delete_forward() {
    auto& line = m_buffer.line_at(m_cursor.row);
    if (m_cursor.column < line.size()) {
        line.erase(line.begin() + static_cast<std::ptrdiff_t>(m_cursor.column));
        m_buffer.mark_dirty();
        return;
    }

    if (m_cursor.row + 1U >= m_buffer.line_count()) {
        return;
    }

    auto next = std::move(m_buffer.line_at(m_cursor.row + 1U));
    line += next;
    m_buffer.erase_line(m_cursor.row + 1U);
}

void session::insert_text(std::string_view text) {
    for (const char character : text) {
        if (character == '\n') {
            insert_newline();
        } else {
            insert_character(static_cast<char32_t>(character));
        }
    }
    publish();
}

void session::set_text(std::string_view text) {
    m_buffer.set_text(text);
    m_cursor = {};
    publish();
}

void session::set_status(std::string text) {
    m_status = std::move(text);
    publish();
}

void session::set_mode(mode new_mode) {
    m_mode = new_mode;
}

void session::move_cursor(int delta_row, int delta_column) {
    clamp_cursor();

    if (delta_row < 0) {
        const auto magnitude = static_cast<std::size_t>(-delta_row);
        m_cursor.row = (m_cursor.row > magnitude) ? m_cursor.row - magnitude : 0U;
    } else if (delta_row > 0) {
        m_cursor.row = std::min(m_cursor.row + static_cast<std::size_t>(delta_row),
                                m_buffer.line_count() - 1U);
    }

    const auto length = m_buffer.line_length(m_cursor.row);
    if (delta_column < 0) {
        const auto magnitude = static_cast<std::size_t>(-delta_column);
        m_cursor.column = (m_cursor.column > magnitude) ? m_cursor.column - magnitude : 0U;
    } else if (delta_column > 0) {
        m_cursor.column = std::min(m_cursor.column + static_cast<std::size_t>(delta_column), length);
    }

    m_cursor.column = std::min(m_cursor.column, m_buffer.line_length(m_cursor.row));
}

void session::clamp_cursor() {
    if (m_buffer.line_count() == 0) {
        m_cursor = {};
        return;
    }
    m_cursor.row = std::min(m_cursor.row, m_buffer.line_count() - 1U);
    m_cursor.column = std::min(m_cursor.column, m_buffer.line_length(m_cursor.row));
}

auto session::text() const -> std::string {
    return m_buffer.text();
}

auto session::snapshot() const -> view_state {
    view_state state;
    state.lines = m_buffer.lines();
    state.cursor = m_cursor;
    state.editor_mode = m_mode;
    state.file_name = file_label(m_file);
    state.status = m_status;
    state.modified = m_buffer.modified();
    return state;
}

void session::publish() {
    if (m_view_sink) {
        m_view_sink(snapshot());
    }
}

void session::spawn_save() {
    m_runtime.spawn(save());
}

} // namespace kestrel::core
