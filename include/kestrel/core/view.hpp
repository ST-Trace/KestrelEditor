#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kestrel::core {

enum class mode : std::uint8_t { normal, insert, command };

[[nodiscard]] constexpr auto mode_name(mode value) noexcept -> const char* {
    switch (value) {
        case mode::normal:
            return "NORMAL";
        case mode::insert:
            return "INSERT";
        case mode::command:
            return "COMMAND";
    }
    return "NORMAL";
}

enum class key : std::uint8_t {
    none,
    character,
    escape,
    enter,
    tab,
    backspace,
    delete_forward,
    arrow_up,
    arrow_down,
    arrow_left,
    arrow_right,
    home,
    end,
    page_up,
    page_down,
    save,
    quit,
};

/// A front-end agnostic input event. The FTXUI layer translates its own event
/// type into this, so the editor core never includes a UI header.
struct input_event {
    key kind{key::none};
    char32_t character{0};
};

struct cursor_position {
    std::size_t row{0};
    std::size_t column{0};
};

/// Immutable snapshot handed from the engine strand to the UI thread. The
/// front-end renders only from this: it never reads the editor's live state.
struct view_state {
    std::vector<std::string> lines;
    cursor_position cursor;
    mode editor_mode{mode::normal};
    std::string file_name;
    std::string status;
    bool modified{false};
};

} // namespace kestrel::core
