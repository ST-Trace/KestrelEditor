#include "kestrel/core/Session.hpp"

#include "kestrel/async/FileIO.hpp"
#include "kestrel/core/Utf8.hpp"

#include <algorithm>
#include <format>
#include <system_error>
#include <utility>

namespace Kestrel::Core {

namespace {

constexpr std::size_t kTabWidth = 4;

} // namespace

Session::Session(Async::Runtime& runtime, std::filesystem::path file)
    : _runtime(runtime),
      _filePath(std::move(file)) {}

void Session::SetViewSink(ViewSink sink) {
    _viewSink = std::move(sink);
}

void Session::SetQuitHandler(QuitHandler handler) {
    _quitHandler = std::move(handler);
}

// ---------------------------------------------------------------------------
// File I/O
// ---------------------------------------------------------------------------

auto Session::OpenFile() -> asio::awaitable<void> {
    if (_filePath.empty()) {
        _status = "E32: No file name";
        Publish();
        co_return;
    }

    std::error_code existsError;
    if (!std::filesystem::exists(_filePath, existsError)) {
        // Opening a name that does not exist yet is how new files start; it is
        // not an error, `:w` creates it later.
        _document.SetText("");
        _cursor = {};
        _firstRow = 0;
        _firstColumn = 0;
        _status = std::format("\"{}\" [New]", FileLabel());
        Publish();
        co_return;
    }

    try {
        const auto contents = co_await Async::ReadTextFile(_filePath.string());
        _document.SetText(contents);
        _cursor = {};
        _firstRow = 0;
        _firstColumn = 0;
        _status = std::format("\"{}\" {}L", FileLabel(), _document.LineCount());
    } catch (const std::system_error& error) {
        _document.SetText("");
        _status = std::format("E: read failed: {}", error.what());
    }

    Publish();
}

auto Session::WriteTo(std::filesystem::path target) -> asio::awaitable<bool> {
    try {
        co_await Async::WriteTextFile(target.string(), _document.ToText());
        _document.MarkClean();
        _filePath = std::move(target);
        _status = std::format("\"{}\" {}L written", FileLabel(), _document.LineCount());
        Publish();
        co_return true;
    } catch (const std::system_error& error) {
        _status = std::format("E: write failed: {}", error.what());
        Publish();
        co_return false;
    }
}

auto Session::SaveFile() -> asio::awaitable<bool> {
    if (_filePath.empty()) {
        _status = "E32: No file name";
        Publish();
        co_return false;
    }
    co_return co_await WriteTo(_filePath);
}

auto Session::SaveAndMaybeQuit(std::filesystem::path target, bool quitAfter)
    -> asio::awaitable<void> {
    // Publish first so the write confirmation is on screen before the loop
    // tears the terminal down.
    const bool written = co_await WriteTo(std::move(target));
    if (written && quitAfter) {
        RequestQuit(true);
    }
}

void Session::SpawnWrite(std::filesystem::path target, bool quitAfter) {
    if (target.empty()) {
        _status = "E32: No file name";
        Publish();
        return;
    }
    _runtime.Spawn(SaveAndMaybeQuit(std::move(target), quitAfter));
}

// ---------------------------------------------------------------------------
// Input dispatch
// ---------------------------------------------------------------------------

void Session::Dispatch(const InputEvent& event) {
    if (_quitting) {
        return;
    }

    // Front-end shortcuts bypass the modal state machine.
    if (event.kind == Key::Quit) {
        RequestQuit(true);
        return;
    }
    if (event.kind == Key::Save) {
        SpawnWrite(_filePath, false);
        return;
    }

    switch (_mode) {
        case Mode::Normal:
            HandleNormal(event);
            break;
        case Mode::Insert:
            HandleInsert(event);
            break;
        case Mode::Command:
            HandleCommand(event);
            break;
    }

    ClampCursor();
    EnsureCursorVisible();

    if (!_quitting) {
        Publish();
    }
}

void Session::HandleNormal(const InputEvent& event) {
    switch (event.kind) {
        case Key::Character: {
            if (event.text.empty()) {
                return;
            }
            const char32_t character = event.text.front();

            // Resolve a pending two-key sequence first (dd, gg).
            if (_pendingKey == U'd') {
                _pendingKey = 0;
                if (character == U'd') {
                    DeleteLine();
                    return;
                }
            } else if (_pendingKey == U'g') {
                _pendingKey = 0;
                if (character == U'g') {
                    GoToRow(0);
                    return;
                }
            }

            switch (character) {
                case U'i':
                    SetMode(Mode::Insert);
                    break;
                case U'a':
                    if (_cursor.column < _document.ColumnCount(_cursor.row)) {
                        ++_cursor.column;
                    }
                    SetMode(Mode::Insert);
                    break;
                case U'I':
                    _cursor.column = 0;
                    SetMode(Mode::Insert);
                    break;
                case U'A':
                    _cursor.column = _document.ColumnCount(_cursor.row);
                    SetMode(Mode::Insert);
                    break;
                case U'o':
                    OpenLine(true);
                    break;
                case U'O':
                    OpenLine(false);
                    break;
                case U'h':
                    MoveCursor(0, -1);
                    break;
                case U'j':
                    MoveCursor(1, 0);
                    break;
                case U'k':
                    MoveCursor(-1, 0);
                    break;
                case U'l':
                    MoveCursor(0, 1);
                    break;
                case U'0':
                    _cursor.column = 0;
                    break;
                case U'$':
                    _cursor.column = _document.ColumnCount(_cursor.row);
                    break;
                case U'x':
                    DeleteChar();
                    break;
                case U'G':
                    GoToRow(_document.LineCount() - 1U);
                    break;
                case U'd':
                    _pendingKey = U'd';
                    break;
                case U'g':
                    _pendingKey = U'g';
                    break;
                case U':':
                    _commandLine.clear();
                    SetMode(Mode::Command);
                    break;
                default:
                    break;
            }
            break;
        }

        case Key::Escape:
            _pendingKey = 0;
            break;
        case Key::ArrowUp:
            MoveCursor(-1, 0);
            break;
        case Key::ArrowDown:
            MoveCursor(1, 0);
            break;
        case Key::ArrowLeft:
            MoveCursor(0, -1);
            break;
        case Key::ArrowRight:
            MoveCursor(0, 1);
            break;
        case Key::PageUp:
            MoveCursor(-PageStep(), 0);
            break;
        case Key::PageDown:
            MoveCursor(PageStep(), 0);
            break;
        case Key::Home:
            _cursor.column = 0;
            break;
        case Key::End:
            _cursor.column = _document.ColumnCount(_cursor.row);
            break;
        default:
            break;
    }
}

void Session::HandleInsert(const InputEvent& event) {
    switch (event.kind) {
        case Key::Escape:
            SetMode(Mode::Normal);
            // Vim parks the cursor on the last typed character.
            if (_cursor.column > 0) {
                --_cursor.column;
            }
            break;
        case Key::Character:
            for (const auto codepoint : event.text) {
                InsertCodepoint(codepoint);
            }
            break;
        case Key::Enter:
            InsertNewline();
            break;
        case Key::Backspace:
            Backspace();
            break;
        case Key::Delete:
            DeleteChar();
            break;
        case Key::Tab:
            InsertText(std::string(kTabWidth, ' '));
            break;
        case Key::ArrowUp:
            MoveCursor(-1, 0);
            break;
        case Key::ArrowDown:
            MoveCursor(1, 0);
            break;
        case Key::ArrowLeft:
            MoveCursor(0, -1);
            break;
        case Key::ArrowRight:
            MoveCursor(0, 1);
            break;
        case Key::Home:
            _cursor.column = 0;
            break;
        case Key::End:
            _cursor.column = _document.ColumnCount(_cursor.row);
            break;
        default:
            break;
    }
}

void Session::HandleCommand(const InputEvent& event) {
    switch (event.kind) {
        case Key::Escape:
            _commandLine.clear();
            SetMode(Mode::Normal);
            break;
        case Key::Enter: {
            // Move the line out before executing: the command may quit or start
            // an async write that publishes.
            auto line = std::move(_commandLine);
            _commandLine.clear();
            SetMode(Mode::Normal);
            ExecuteCommand(ParseCommand(line));
            break;
        }
        case Key::Backspace:
            RemoveLastCodepoint(_commandLine);
            break;
        case Key::Character:
            for (const auto codepoint : event.text) {
                if (codepoint >= 0x20 && codepoint != 0x7F) {
                    AppendUtf8(_commandLine, codepoint);
                }
            }
            break;
        default:
            break;
    }
}

void Session::ExecuteCommand(const Command& command) {
    if (!command.error.empty()) {
        _status = command.error;
        return;
    }

    switch (command.kind) {
        case CommandKind::None:
            _status.clear();
            break;
        case CommandKind::Quit:
            RequestQuit(false);
            break;
        case CommandKind::ForceQuit:
            RequestQuit(true);
            break;
        case CommandKind::Write:
            SpawnWrite(ResolveTarget(command.argument), false);
            break;
        case CommandKind::WriteQuit:
        case CommandKind::WriteQuitForce:
            SpawnWrite(ResolveTarget(command.argument), true);
            break;
        case CommandKind::Help:
            _status = std::string{HelpText()};
            break;
    }
}

auto Session::ResolveTarget(std::string_view argument) const -> std::filesystem::path {
    if (argument.empty()) {
        return _filePath;
    }
    return std::filesystem::path{std::string{argument}};
}

// ---------------------------------------------------------------------------
// Editing primitives
// ---------------------------------------------------------------------------

void Session::InsertCodepoint(char32_t codepoint) {
    // Control keys arrive as their own InputEvent; anything left here that is
    // not printable would corrupt the line.
    if (codepoint < 0x20 || codepoint == 0x7F) {
        return;
    }

    auto& line = CurrentLine();
    std::string encoded;
    AppendUtf8(encoded, codepoint);
    line.insert(CursorByteOffset(), encoded);
    ++_cursor.column;
    _document.MarkDirty();
}

void Session::InsertNewline() {
    auto& line = CurrentLine();
    const auto offset = CursorByteOffset();

    auto tail = line.substr(offset);
    line.erase(offset);
    _document.InsertLine(_cursor.row + 1U, std::move(tail));

    ++_cursor.row;
    _cursor.column = 0;
}

void Session::Backspace() {
    if (_cursor.column > 0) {
        auto& line = CurrentLine();
        const auto end = CursorByteOffset();
        const auto start = ByteOffsetAt(line, _cursor.column - 1U);
        line.erase(start, end - start);
        --_cursor.column;
        _document.MarkDirty();
        return;
    }

    if (_cursor.row == 0) {
        return;
    }

    const auto previousColumns = _document.ColumnCount(_cursor.row - 1U);
    _document.Line(_cursor.row - 1U) += _document.Line(_cursor.row);
    _document.EraseLine(_cursor.row);
    --_cursor.row;
    _cursor.column = previousColumns;
}

void Session::DeleteChar() {
    auto& line = CurrentLine();
    const auto start = CursorByteOffset();
    const auto end = ByteOffsetAt(line, _cursor.column + 1U);

    if (start < end) {
        line.erase(start, end - start);
        _document.MarkDirty();
        return;
    }

    // Past the end of the line: join with the next one.
    if (_cursor.row + 1U >= _document.LineCount()) {
        return;
    }
    line += _document.Line(_cursor.row + 1U);
    _document.EraseLine(_cursor.row + 1U);
}

void Session::DeleteLine() {
    if (_document.LineCount() <= 1U) {
        if (!_document.Line(0).empty()) {
            _document.Line(0).clear();
            _document.MarkDirty();
        }
        _cursor = {};
        return;
    }

    _document.EraseLine(_cursor.row);
    if (_cursor.row >= _document.LineCount()) {
        _cursor.row = _document.LineCount() - 1U;
    }
    _cursor.column = 0;
}

void Session::OpenLine(bool below) {
    const auto row = below ? _cursor.row + 1U : _cursor.row;
    _document.InsertLine(row, std::string{});
    _cursor.row = row;
    _cursor.column = 0;
    SetMode(Mode::Insert);
}

void Session::GoToRow(std::size_t row) {
    _cursor.row = std::min(row, _document.LineCount() - 1U);
    _cursor.column = 0;
}

// ---------------------------------------------------------------------------
// Public editing surface (ops layer, scripts, self test)
// ---------------------------------------------------------------------------

void Session::InsertText(std::string_view text) {
    for (const auto codepoint : DecodeUtf8(text)) {
        if (codepoint == U'\n') {
            InsertNewline();
        } else if (codepoint != U'\r') {
            InsertCodepoint(codepoint);
        }
    }

    ClampCursor();
    EnsureCursorVisible();
    if (!_quitting) {
        Publish();
    }
}

void Session::SetText(std::string_view text) {
    _document.SetText(text);
    _cursor = {};
    _firstRow = 0;
    _firstColumn = 0;
    Publish();
}

void Session::SetStatus(std::string text) {
    _status = std::move(text);
    Publish();
}

void Session::SetMode(Mode mode) {
    _mode = mode;
    _pendingKey = 0;
}

void Session::MoveCursor(int deltaRow, int deltaColumn) {
    ClampCursor();

    if (deltaRow < 0) {
        const auto step = static_cast<std::size_t>(-deltaRow);
        _cursor.row = (_cursor.row > step) ? _cursor.row - step : 0U;
    } else if (deltaRow > 0) {
        _cursor.row = std::min(_cursor.row + static_cast<std::size_t>(deltaRow),
                               _document.LineCount() - 1U);
    }

    const auto columns = _document.ColumnCount(_cursor.row);
    if (deltaColumn < 0) {
        const auto step = static_cast<std::size_t>(-deltaColumn);
        _cursor.column = (_cursor.column > step) ? _cursor.column - step : 0U;
    } else if (deltaColumn > 0) {
        _cursor.column = std::min(_cursor.column + static_cast<std::size_t>(deltaColumn), columns);
    }

    _cursor.column = std::min(_cursor.column, _document.ColumnCount(_cursor.row));
}

void Session::RequestQuit(bool force) {
    if (_document.Modified() && !force) {
        _status = "E37: No write since last change (add ! to override)";
        Publish();
        return;
    }

    _quitting = true;
    if (_quitHandler) {
        _quitHandler();
    }
}

auto Session::Text() const -> std::string {
    return _document.ToText();
}

auto Session::Snapshot() const -> ViewState {
    ViewState state;
    state.lines = _document.Lines();
    state.cursor = _cursor;
    state.editorMode = _mode;
    state.fileName = FileLabel();
    state.status = _status;
    state.commandLine = _commandLine;
    state.modified = _document.Modified();
    state.firstRow = _firstRow;
    state.firstColumn = _firstColumn;
    return state;
}

void Session::Publish() {
    if (_viewSink) {
        _viewSink(Snapshot());
    }
}

void Session::SetViewport(std::size_t rows, std::size_t columns) {
    _viewportRows = rows;
    _viewportColumns = columns;
    EnsureCursorVisible();
    if (!_quitting) {
        Publish();
    }
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

auto Session::PageStep() const noexcept -> int {
    if (_viewportRows > 1U) {
        return static_cast<int>(_viewportRows - 1U);
    }
    return 10;
}

auto Session::CurrentLine() -> std::string& {
    if (_cursor.row >= _document.LineCount()) {
        return _document.Line(_document.LineCount() - 1U);
    }
    return _document.Line(_cursor.row);
}

auto Session::CursorByteOffset() const -> std::size_t {
    if (_cursor.row >= _document.LineCount()) {
        return 0;
    }
    return ByteOffsetAt(_document.Line(_cursor.row), _cursor.column);
}

auto Session::FileLabel() const -> std::string {
    if (_filePath.empty()) {
        return "[No Name]";
    }
    return _filePath.filename().string();
}

void Session::ClampCursor() {
    if (_document.LineCount() == 0) {
        _cursor = {};
        return;
    }
    _cursor.row = std::min(_cursor.row, _document.LineCount() - 1U);
    _cursor.column = std::min(_cursor.column, _document.ColumnCount(_cursor.row));
}

void Session::EnsureCursorVisible() {
    const auto lineCount = _document.LineCount();

    if (_viewportRows > 0) {
        if (_cursor.row < _firstRow) {
            _firstRow = _cursor.row;
        }
        if (_cursor.row >= _firstRow + _viewportRows) {
            _firstRow = _cursor.row - _viewportRows + 1U;
        }
        const auto maxFirstRow = (lineCount > _viewportRows) ? lineCount - _viewportRows : 0U;
        _firstRow = std::min(_firstRow, maxFirstRow);
    }

    if (_viewportColumns > 0) {
        if (_cursor.column < _firstColumn) {
            _firstColumn = _cursor.column;
        }
        if (_cursor.column >= _firstColumn + _viewportColumns) {
            _firstColumn = _cursor.column - _viewportColumns + 1U;
        }
    }
}

} // namespace Kestrel::Core
