#pragma once

#include "kestrel/async/runtime.hpp"
#include "kestrel/core/buffer.hpp"
#include "kestrel/core/view.hpp"

#include <asio.hpp>

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace kestrel::core {

/// Owns the document and the editing state.
///
/// Every method here runs on the engine strand (see async::runtime). The
/// front-end sends input events in and gets immutable view snapshots out;
/// nothing else crosses the boundary.
class session {
public:
    using view_sink = std::function<void(const view_state&)>;
    using quit_handler = std::function<void()>;

    session(async::runtime& runtime, std::filesystem::path file);

    session(const session&) = delete;
    session& operator=(const session&) = delete;

    void set_view_sink(view_sink sink);
    void set_quit_handler(quit_handler handler);

    [[nodiscard]] auto file() const noexcept -> const std::filesystem::path& { return m_file; }
    [[nodiscard]] auto document() const noexcept -> const buffer& { return m_buffer; }
    [[nodiscard]] auto document() noexcept -> buffer& { return m_buffer; }
    [[nodiscard]] auto current_mode() const noexcept -> mode { return m_mode; }

    /// Apply a front-end input event (strand only).
    void dispatch(const input_event& event);

    /// Push a snapshot to the view sink (strand only).
    void publish();

    /// Load / write the document through asio's file I/O.
    auto open() -> asio::awaitable<void>;
    auto save() -> asio::awaitable<void>;

    /// Operation surface used by the ops layer and, through it, by scripts.
    void insert_text(std::string_view text);
    void set_text(std::string_view text);
    void set_status(std::string text);
    void set_mode(mode new_mode);
    void move_cursor(int delta_row, int delta_column);
    [[nodiscard]] auto text() const -> std::string;
    [[nodiscard]] auto snapshot() const -> view_state;

private:
    void handle_normal(const input_event& event);
    void handle_insert(const input_event& event);
    void insert_character(char32_t character);
    void insert_newline();
    void backspace();
    void delete_forward();
    void clamp_cursor();
    void spawn_save();

    async::runtime& m_runtime;
    std::filesystem::path m_file;
    buffer m_buffer;
    cursor_position m_cursor;
    mode m_mode{mode::normal};
    std::string m_status;
    view_sink m_view_sink;
    quit_handler m_quit_handler;
};

} // namespace kestrel::core
