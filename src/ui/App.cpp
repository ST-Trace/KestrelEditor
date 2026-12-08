#include "kestrel/ui/App.hpp"

#include "kestrel/async/Runtime.hpp"
#include "kestrel/core/Session.hpp"
#include "kestrel/core/TextLayout.hpp"
#include "kestrel/core/Utf8.hpp"
#include "kestrel/core/View.hpp"
#include "kestrel/script/ScriptRuntime.hpp"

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

namespace Kestrel::Ui {

namespace {

/// The status line plus the message / command line.
constexpr int kBottomRows = 2;

constexpr char32_t kCtrlC = 0x03;
constexpr char32_t kCtrlQ = 0x11;
constexpr char32_t kCtrlS = 0x13;
constexpr char32_t kCtrlV = 0x16;

auto MapEvent(const ftxui::Event& event) -> Core::InputEvent {
    using Core::Key;

    if (event.is_character()) {
        auto text = Core::DecodeUtf8(event.character());
        if (text.empty()) {
            return {};
        }
        return Core::InputEvent{.kind = Key::Character, .text = std::move(text)};
    }

    if (event == ftxui::Event::Escape) {
        return {.kind = Key::Escape};
    }
    if (event == ftxui::Event::Return) {
        return {.kind = Key::Enter};
    }
    if (event == ftxui::Event::Tab) {
        return {.kind = Key::Tab};
    }
    if (event == ftxui::Event::Backspace) {
        return {.kind = Key::Backspace};
    }
    if (event == ftxui::Event::Delete) {
        return {.kind = Key::Delete};
    }
    if (event == ftxui::Event::ArrowUp) {
        return {.kind = Key::ArrowUp};
    }
    if (event == ftxui::Event::ArrowDown) {
        return {.kind = Key::ArrowDown};
    }
    if (event == ftxui::Event::ArrowLeft) {
        return {.kind = Key::ArrowLeft};
    }
    if (event == ftxui::Event::ArrowRight) {
        return {.kind = Key::ArrowRight};
    }
    if (event == ftxui::Event::Home) {
        return {.kind = Key::Home};
    }
    if (event == ftxui::Event::End) {
        return {.kind = Key::End};
    }
    if (event == ftxui::Event::PageUp) {
        return {.kind = Key::PageUp};
    }
    if (event == ftxui::Event::PageDown) {
        return {.kind = Key::PageDown};
    }

    return {};
}

struct LineStyle {
    std::size_t firstColumn{0};
    std::size_t cursorColumn{0};
    bool caret{false};
    bool hasSelection{false};
    std::size_t selectionBegin{0};
    /// Inclusive, in codepoints of the unexpanded line.
    std::size_t selectionEnd{0};
};

/// Draw one line: tabs are expanded first, then the display text is cut at the
/// caret and the selection edges so each segment can carry its own decoration.
/// Columns are codepoints, so multi-byte text is split at a real character
/// boundary instead of inside a UTF-8 sequence.
auto RenderLine(const Core::ExpandedLine& expanded, const LineStyle& style) -> ftxui::Element {
    const auto count = expanded.offsets.empty() ? std::size_t{0} : expanded.offsets.size() - 1;
    const auto first = std::min(style.firstColumn, count);
    const auto caretColumn = std::min(style.cursorColumn, count);
    const auto selectionEnd =
        std::min(style.selectionEnd, (count == 0) ? std::size_t{0} : count - 1);

    std::vector<std::size_t> cuts{first};
    if (style.caret) {
        cuts.push_back(caretColumn);
        cuts.push_back(std::min(caretColumn + 1, count));
    }
    if (style.hasSelection) {
        cuts.push_back(std::min(style.selectionBegin, count));
        cuts.push_back(std::min(selectionEnd + 1, count));
    }
    cuts.push_back(count);

    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());

    ftxui::Elements segments;
    for (std::size_t index = 0; index + 1 < cuts.size(); ++index) {
        const auto begin = cuts[index];
        const auto end = cuts[index + 1];
        if (begin >= end) {
            continue;
        }

        const auto byteBegin = expanded.offsets[begin];
        const auto byteEnd = expanded.offsets[end];
        auto element = ftxui::text(expanded.text.substr(byteBegin, byteEnd - byteBegin));

        if (style.hasSelection && begin >= style.selectionBegin && begin <= selectionEnd) {
            element = element | ftxui::bgcolor(ftxui::Color::GrayDark);
        }
        if (style.caret && caretColumn >= begin && caretColumn < end) {
            element = element | ftxui::inverted;
        }
        segments.push_back(element);
    }

    // The caret parked past the last character still needs a cell to sit on.
    if (style.caret && caretColumn >= count) {
        segments.push_back(ftxui::text(" ") | ftxui::inverted);
    }

    if (segments.empty()) {
        return ftxui::text("");
    }
    return ftxui::hbox(std::move(segments));
}

} // namespace

struct App::Impl {
    Impl(Async::Runtime& runtime, Core::Session& session, Ops::OpRegistry& registry,
         std::vector<Script::EngineInfo> scriptEngines)
        : _runtime(runtime),
          _session(session),
          _registry(registry),
          _engines(std::move(scriptEngines)),
          _screen(ftxui::ScreenInteractive::Fullscreen()) {
        // Ctrl-C is a copy key here, and a stray one must never kill the editor
        // with unsaved work, so the terminal default is disabled either way.
        _screen.ForceHandleCtrlC(false);
    }

    /// Engine strand -> UI thread. The snapshot is heap allocated so the posting
    /// thread never touches UI-owned state.
    void PushView(const Core::ViewState& state) {
        auto snapshot = std::make_shared<Core::ViewState>(state);
        _screen.Post([this, snapshot] {
            _view = *snapshot;
            _screen.PostEvent(ftxui::Event::Custom);
        });
    }

    [[nodiscard]] auto Render() -> ftxui::Element;
    [[nodiscard]] auto RenderRow(std::size_t rowIndex, int gutter) -> ftxui::Element;
    auto HandleEvent(const ftxui::Event& event) -> bool;
    void ReportViewport(std::size_t rows, std::size_t columns);
    [[nodiscard]] auto EngineSummary() const -> std::string;

    Async::Runtime& _runtime;
    Core::Session& _session;
    Ops::OpRegistry& _registry;
    std::vector<Script::EngineInfo> _engines;
    ftxui::ScreenInteractive _screen;
    Core::ViewState _view;
    std::size_t _reportedRows{0};
    std::size_t _reportedColumns{0};
};

auto App::Impl::EngineSummary() const -> std::string {
    std::string summary;
    for (const auto& engine : _engines) {
        if (!engine.available) {
            continue;
        }
        if (!summary.empty()) {
            summary += ' ';
        }
        summary += engine.name;
    }
    return summary;
}

void App::Impl::ReportViewport(std::size_t rows, std::size_t columns) {
    if (rows == _reportedRows && columns == _reportedColumns) {
        return;
    }
    _reportedRows = rows;
    _reportedColumns = columns;
    _runtime.Post([this, rows, columns] { _session.SetViewport(rows, columns); });
}

auto App::Impl::RenderRow(std::size_t rowIndex, int gutter) -> ftxui::Element {
    const auto number = std::format("{:>{}} ", rowIndex + 1U, gutter - 1);

    if (rowIndex >= _view.lines.size()) {
        return ftxui::hbox({
            ftxui::text(number) | ftxui::dim,
            ftxui::text("~") | ftxui::dim,
        });
    }

    const auto expanded = Core::ExpandLine(_view.lines[rowIndex]);
    const auto count = expanded.offsets.empty() ? std::size_t{0} : expanded.offsets.size() - 1;

    LineStyle style{
        .firstColumn = _view.firstColumn,
        .cursorColumn = _view.cursor.column,
        .caret = rowIndex == _view.cursor.row && _view.editorMode != Core::Mode::Command,
    };

    if (_view.hasSelection && rowIndex >= _view.selectionBegin.row &&
        rowIndex <= _view.selectionEnd.row) {
        style.hasSelection = true;
        if (_view.selectionLinewise) {
            style.selectionBegin = 0;
            style.selectionEnd = count;
        } else {
            style.selectionBegin =
                (rowIndex == _view.selectionBegin.row) ? _view.selectionBegin.column : 0;
            style.selectionEnd = (rowIndex == _view.selectionEnd.row)
                                     ? _view.selectionEnd.column
                                     : (count == 0 ? 0 : count - 1);
        }
    }

    return ftxui::hbox({
        ftxui::text(number) | ftxui::dim,
        RenderLine(expanded, style),
    });
}

auto App::Impl::Render() -> ftxui::Element {
    const int totalRows = std::max(3, _screen.dimy());
    const int totalColumns = std::max(20, _screen.dimx());
    const int textRows = std::max(1, totalRows - kBottomRows);

    // Gutter width follows the line count so the numbers never jump around.
    const auto lineCount = std::max<std::size_t>(_view.lines.size(), 1U);
    int digits = 1;
    for (auto value = lineCount; value >= 10U; value /= 10U) {
        ++digits;
    }
    const int gutter = digits + 1;
    const int textColumns = std::max(4, totalColumns - gutter);

    ReportViewport(static_cast<std::size_t>(textRows), static_cast<std::size_t>(textColumns));

    ftxui::Elements rows;
    rows.reserve(static_cast<std::size_t>(textRows));
    for (int offset = 0; offset < textRows; ++offset) {
        rows.push_back(RenderRow(_view.firstRow + static_cast<std::size_t>(offset), gutter));
    }

    auto modeElement = ftxui::text(std::format(" {} ", Core::ModeName(_view.editorMode))) |
                       ftxui::bold;
    if (_view.editorMode != Core::Mode::Normal) {
        modeElement = modeElement | ftxui::inverted;
    }

    const auto fileText = std::format("{}{}", _view.fileName, _view.modified ? " [+]" : "");
    const auto position = std::format("{}:{}", _view.cursor.row + 1U, _view.cursor.column + 1U);

    auto statusRow = ftxui::hbox({
        modeElement,
        ftxui::text(" " + fileText) | ftxui::flex,
        ftxui::text(EngineSummary()) | ftxui::dim,
        ftxui::text("  "),
        ftxui::text(position),
        ftxui::text(" "),
    });

    ftxui::Element messageRow;
    if (_view.editorMode == Core::Mode::Command) {
        messageRow = ftxui::hbox({
                         ftxui::text(":"),
                         ftxui::text(_view.commandLine),
                         ftxui::text(" ") | ftxui::inverted,
                     }) |
                     ftxui::flex;
    } else {
        messageRow = ftxui::hbox({ftxui::text(_view.status) | ftxui::dim}) | ftxui::flex;
    }

    return ftxui::vbox({
        ftxui::vbox(std::move(rows)) | ftxui::flex,
        statusRow,
        messageRow,
    });
}

auto App::Impl::HandleEvent(const ftxui::Event& event) -> bool {
    if (event.is_character()) {
        const auto characters = event.character();
        if (characters.size() == 1) {
            const auto code = static_cast<char32_t>(
                static_cast<unsigned char>(characters.front()));
            if (code == kCtrlC) {
                _runtime.Post([this] { _session.Dispatch({.kind = Core::Key::Copy}); });
                return true;
            }
            if (code == kCtrlV) {
                _runtime.Post([this] { _session.Dispatch({.kind = Core::Key::Paste}); });
                return true;
            }
            if (code == kCtrlS) {
                _runtime.Post([this] { _session.Dispatch({.kind = Core::Key::Save}); });
                return true;
            }
            if (code == kCtrlQ) {
                _runtime.Post([this] { _session.Dispatch({.kind = Core::Key::Quit}); });
                return true;
            }
        }
    }

    const auto mapped = MapEvent(event);
    if (mapped.kind == Core::Key::None) {
        return false;
    }

    // The UI thread only enqueues; the engine owns the document.
    _runtime.Post([this, mapped] { _session.Dispatch(mapped); });
    return true;
}

App::App(Async::Runtime& runtime, Core::Session& session, Ops::OpRegistry& registry,
         std::vector<Script::EngineInfo> engines)
    : _impl(std::make_unique<Impl>(runtime, session, registry, std::move(engines))) {}

App::~App() = default;

void App::Run() {
    auto* state = _impl.get();

    state->_session.SetViewSink(
        [state](const Core::ViewState& snapshot) { state->PushView(snapshot); });
    state->_session.SetQuitHandler([state] {
        // Called from the engine strand: hop back to the UI thread before
        // touching FTXUI.
        state->_screen.Post([state] { state->_screen.ExitLoopClosure()(); });
    });

    // First frame: the session is still owned by this thread, so a direct
    // snapshot is safe and avoids a startup race with the engine.
    state->_view = state->_session.Snapshot();

    auto component = ftxui::Renderer([state] { return state->Render(); });
    component = ftxui::CatchEvent(
        component, [state](const ftxui::Event& event) { return state->HandleEvent(event); });

    state->_screen.Loop(component);
}

} // namespace Kestrel::Ui
