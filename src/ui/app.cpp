#include "kestrel/ui/app.hpp"

#include "kestrel/async/runtime.hpp"
#include "kestrel/core/session.hpp"
#include "kestrel/core/view.hpp"
#include "kestrel/script/runtime.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kestrel::ui {

namespace {

constexpr int kGutterWidth = 4;
constexpr int kStatusRows = 2;
constexpr char32_t kCtrlQ = 0x11;
constexpr char32_t kCtrlS = 0x13;

auto map_event(const ftxui::Event& event) -> core::input_event {
    using core::key;

    if (event.is_character()) {
        const auto characters = event.character();
        if (!characters.empty()) {
            return core::input_event{.kind = key::character,
                                     .character = static_cast<char32_t>(
                                         static_cast<unsigned char>(characters.front()))};
        }
        return {};
    }

    if (event == ftxui::Event::Escape) {
        return {.kind = key::escape};
    }
    if (event == ftxui::Event::Return) {
        return {.kind = key::enter};
    }
    if (event == ftxui::Event::Tab) {
        return {.kind = key::tab};
    }
    if (event == ftxui::Event::Backspace) {
        return {.kind = key::backspace};
    }
    if (event == ftxui::Event::Delete) {
        return {.kind = key::delete_forward};
    }
    if (event == ftxui::Event::ArrowUp) {
        return {.kind = key::arrow_up};
    }
    if (event == ftxui::Event::ArrowDown) {
        return {.kind = key::arrow_down};
    }
    if (event == ftxui::Event::ArrowLeft) {
        return {.kind = key::arrow_left};
    }
    if (event == ftxui::Event::ArrowRight) {
        return {.kind = key::arrow_right};
    }
    if (event == ftxui::Event::Home) {
        return {.kind = key::home};
    }
    if (event == ftxui::Event::End) {
        return {.kind = key::end};
    }
    if (event == ftxui::Event::PageUp) {
        return {.kind = key::page_up};
    }
    if (event == ftxui::Event::PageDown) {
        return {.kind = key::page_down};
    }

    return {};
}

/// Render one buffer line, drawing the caret as an inverted cell.
auto render_line(const std::string& line, std::size_t column, bool caret) -> ftxui::Element {
    if (!caret) {
        return ftxui::text(line.empty() ? std::string{" "} : line);
    }

    column = std::min(column, line.size());
    const auto before = line.substr(0, column);
    const auto at = column < line.size() ? line.substr(column, 1U) : std::string{" "};
    const auto after = column < line.size() ? line.substr(column + 1U) : std::string{};

    return ftxui::hbox({
        ftxui::text(before),
        ftxui::text(at) | ftxui::inverted,
        ftxui::text(after),
    });
}

} // namespace

struct app::impl {
    impl(async::runtime& async_runtime, core::session& editor_session, ops::registry& op_registry,
         std::vector<script::engine_info> script_engines)
        : runtime(async_runtime),
          session(editor_session),
          registry(op_registry),
          engines(std::move(script_engines)),
          screen(ftxui::ScreenInteractive::Fullscreen()) {}

    /// Engine strand -> UI thread. Allocates the snapshot so the posting thread
    /// does not touch the UI-owned state.
    void push_view(const core::view_state& state) {
        auto snapshot = std::make_shared<core::view_state>(state);
        screen.Post([this, snapshot] {
            view = *snapshot;
            screen.PostEvent(ftxui::Event::Custom);
        });
    }

    [[nodiscard]] auto render() -> ftxui::Element;
    auto handle_event(const ftxui::Event& event) -> bool;

    async::runtime& runtime;
    core::session& session;
    ops::registry& registry;
    std::vector<script::engine_info> engines;
    ftxui::ScreenInteractive screen;
    core::view_state view;
};

auto app::impl::render() -> ftxui::Element {
    const int total_rows = std::max(3, screen.dimy());
    const int total_columns = std::max(20, screen.dimx());
    const int text_rows = std::max(1, total_rows - kStatusRows);

    const auto cursor_row = static_cast<int>(view.cursor.row);
    int first_row = 0;
    if (cursor_row >= text_rows) {
        first_row = cursor_row - text_rows + 1;
    }

    ftxui::Elements rows;
    rows.reserve(static_cast<std::size_t>(text_rows));

    for (int offset = 0; offset < text_rows; ++offset) {
        const auto row_index = static_cast<std::size_t>(first_row + offset);
        const auto number = std::format("{:>{}} ", row_index + 1U, kGutterWidth - 1);

        if (row_index >= view.lines.size()) {
            rows.push_back(ftxui::hbox({
                ftxui::text(number) | ftxui::dim,
                ftxui::text("~") | ftxui::dim,
            }));
            continue;
        }

        const auto& line = view.lines[row_index];
        const bool caret = row_index == view.cursor.row;

        rows.push_back(ftxui::hbox({
            ftxui::text(number) | ftxui::dim,
            render_line(line, view.cursor.column, caret) | ftxui::flex,
        }));
    }

    const auto mode_text = std::string{core::mode_name(view.editor_mode)};
    auto mode_element = ftxui::text(std::format(" {} ", mode_text)) | ftxui::bold;
    mode_element = (view.editor_mode == core::mode::insert) ? (mode_element | ftxui::inverted)
                                                           : mode_element;

    const auto position = std::format("{}:{}", view.cursor.row + 1U, view.cursor.column + 1U);
    const auto file_text =
        std::format("{}{}", view.file_name, view.modified ? " [+]" : "");

    auto status_left = ftxui::hbox({
        mode_element,
        ftxui::text(std::format(" {} ", file_text)),
        ftxui::text(view.status) | ftxui::dim,
    });

    std::string engine_text = "no scripts";
    for (const auto& engine : engines) {
        if (!engine.available) {
            continue;
        }
        engine_text = engine_text == "no scripts" ? std::string{engine.name}
                                                  : engine_text + " " + engine.name;
    }

    auto status_right = ftxui::hbox({
        ftxui::text(engine_text) | ftxui::dim,
        ftxui::text(" "),
        ftxui::text(position),
    });

    return ftxui::vbox({
               ftxui::vbox(std::move(rows)) | ftxui::flex,
               ftxui::filler(),
               ftxui::separator(),
               ftxui::hbox({status_left | ftxui::flex, status_right}) | ftxui::flex,
           }) |
           ftxui::border |
           ftxui::size(ftxui::WIDTH, ftxui::EQUAL, total_columns);
}

auto app::impl::handle_event(const ftxui::Event& event) -> bool {
    if (event.is_character()) {
        const auto characters = event.character();
        if (!characters.empty()) {
            const auto code = static_cast<unsigned char>(characters.front());
            if (code == kCtrlQ) {
                screen.ExitLoopClosure()();
                return true;
            }
            if (code == kCtrlS) {
                runtime.post([this] { session.dispatch({.kind = core::key::save}); });
                return true;
            }
        }
    }

    const auto mapped = map_event(event);
    if (mapped.kind == core::key::none) {
        return false;
    }

    // The UI thread only enqueues; the engine owns the document.
    runtime.post([this, mapped] { session.dispatch(mapped); });
    return true;
}

app::app(async::runtime& runtime, core::session& session, ops::registry& registry,
         std::vector<script::engine_info> engines)
    : m_impl(std::make_unique<impl>(runtime, session, registry, std::move(engines))) {}

app::~app() = default;

void app::run() {
    auto* state = m_impl.get();

    state->session.set_view_sink([state](const core::view_state& snapshot) {
        state->push_view(snapshot);
    });
    state->session.set_quit_handler([state] { state->screen.ExitLoopClosure()(); });

    // First frame: the session is still owned by this thread, so a direct
    // snapshot is safe and avoids a startup race with the engine.
    state->view = state->session.snapshot();

    auto component = ftxui::Renderer([state] { return state->render(); });
    component = ftxui::CatchEvent(
        component, [state](const ftxui::Event& event) { return state->handle_event(event); });

    state->screen.Loop(component);
}

} // namespace kestrel::ui
