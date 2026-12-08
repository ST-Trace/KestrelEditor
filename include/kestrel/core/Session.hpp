#pragma once

#include <asio.hpp>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

#include "kestrel/async/Runtime.hpp"
#include "kestrel/core/Command.hpp"
#include "kestrel/core/TextBuffer.hpp"
#include "kestrel/core/View.hpp"

namespace Kestrel::Core {

/// Owns the document and the editing state.
///
/// Every method here runs on the engine strand (see Async::Runtime). The
/// front-end sends input events in and gets immutable view snapshots out;
/// nothing else crosses the boundary.
class Session {
public:
    using ViewSink = std::function<void(const ViewState&)>;
    using QuitHandler = std::function<void()>;

    Session(Async::Runtime& runtime, std::filesystem::path file);

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void SetViewSink(ViewSink sink);
    void SetQuitHandler(QuitHandler handler);

    [[nodiscard]] auto FilePath() const noexcept -> const std::filesystem::path& {
        return _filePath;
    }
    [[nodiscard]] auto Document() noexcept -> TextBuffer& { return _document; }
    [[nodiscard]] auto Document() const noexcept -> const TextBuffer& { return _document; }
    [[nodiscard]] auto CurrentMode() const noexcept -> Mode { return _mode; }

    /// Terminal size in cells, reported by the front-end. The session keeps the
    /// scroll origin inside these bounds so the caret is always visible.
    void SetViewport(std::size_t rows, std::size_t columns);

    /// Apply a front-end input event (strand only).
    void Dispatch(const InputEvent& event);

    /// Push a snapshot to the view sink (strand only).
    void Publish();

    /// Load / write the document through asio's file I/O.
    [[nodiscard]] auto OpenFile() -> asio::awaitable<void>;
    [[nodiscard]] auto SaveFile() -> asio::awaitable<bool>;

    /// Operation surface used by the ops layer and, through it, by scripts.
    void InsertText(std::string_view text);
    void SetText(std::string_view text);
    void SetStatus(std::string text);
    void SetMode(Mode mode);
    void MoveCursor(int deltaRow, int deltaColumn);
    void RequestQuit(bool force);
    [[nodiscard]] auto Text() const -> std::string;
    [[nodiscard]] auto Snapshot() const -> ViewState;

private:
    void HandleNormal(const InputEvent& event);
    void HandleInsert(const InputEvent& event);
    void HandleCommand(const InputEvent& event);

    void InsertCodepoint(char32_t codepoint);
    void InsertNewline();
    void Backspace();
    void DeleteChar();
    void DeleteLine();
    void OpenLine(bool below);
    void GoToRow(std::size_t row);

    void ExecuteCommand(const Command& command);
    void SpawnWrite(std::filesystem::path target, bool quitAfter);
    [[nodiscard]] auto WriteTo(std::filesystem::path target) -> asio::awaitable<bool>;
    [[nodiscard]] auto SaveAndMaybeQuit(std::filesystem::path target, bool quitAfter)
        -> asio::awaitable<void>;
    [[nodiscard]] auto ResolveTarget(std::string_view argument) const -> std::filesystem::path;

    void ClampCursor();
    void EnsureCursorVisible();
    [[nodiscard]] auto PageStep() const noexcept -> int;
    [[nodiscard]] auto CurrentLine() -> std::string&;
    [[nodiscard]] auto CursorByteOffset() const -> std::size_t;
    [[nodiscard]] auto FileLabel() const -> std::string;

    Async::Runtime& _runtime;
    std::filesystem::path _filePath;
    TextBuffer _document;
    CursorPosition _cursor;
    Mode _mode{Mode::Normal};
    std::string _status;
    std::string _commandLine;
    /// First key of a two-key normal-mode sequence (dd, gg).
    char32_t _pendingKey{0};
    std::size_t _viewportRows{0};
    std::size_t _viewportColumns{0};
    std::size_t _firstRow{0};
    std::size_t _firstColumn{0};
    bool _quitting{false};
    ViewSink _viewSink;
    QuitHandler _quitHandler;
};

} // namespace Kestrel::Core
