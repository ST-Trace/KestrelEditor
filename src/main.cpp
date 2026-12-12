#include "clavix/Version.hpp"
#include "clavix/async/FileIO.hpp"
#include "clavix/async/Runtime.hpp"
#include "clavix/config/Config.hpp"
#include "clavix/core/Command.hpp"
#include "clavix/core/Session.hpp"
#include "clavix/core/Utf8.hpp"
#include "clavix/core/View.hpp"
#include "clavix/lsp/Protocol.hpp"
#include "clavix/ops/Registry.hpp"
#include "clavix/platform/Clipboard.hpp"
#include "clavix/platform/Log.hpp"
#include "clavix/script/ScriptRuntime.hpp"
#include "clavix/ui/App.hpp"
#include "clavix/ui/Canvas.hpp"

#include <quill/Frontend.h>
#include <quill/LogMacros.h>

#include <array>
#include <chrono>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace Clavix;

struct CliOptions {
    std::filesystem::path file;
    std::filesystem::path config;
    bool showHelp{false};
    bool showVersion{false};
    bool showEngines{false};
    bool selfTest{false};
    bool canvasDemo{false};
};

void PrintUsage() {
    std::println("usage: Clavix [options] [file]");
    std::println();
    std::println("options:");
    std::println("  -h, --help         show this help and exit");
    std::println("  -v, --version      show version information and exit");
    std::println("  -e, --engines      list embedded scripting engines and exit");
    std::println("      --selftest     run the startup self test without the TUI");
    std::println("      --canvas-demo  draw one frame into a canvas and dump it as ANSI");
    std::println("  -c, --config PATH  read settings from PATH (JSON)");
}

auto ParseCli(int argc, char** argv) -> CliOptions {
    CliOptions options;

    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};

        if (argument == "-h" || argument == "--help") {
            options.showHelp = true;
        } else if (argument == "-v" || argument == "--version") {
            options.showVersion = true;
        } else if (argument == "-e" || argument == "--engines") {
            options.showEngines = true;
        } else if (argument == "--selftest") {
            options.selfTest = true;
        } else if (argument == "--canvas-demo") {
            options.canvasDemo = true;
        } else if (argument == "-c" || argument == "--config") {
            if (index + 1 >= argc) {
                throw std::invalid_argument("--config expects a path");
            }
            options.config = argv[++index];
        } else if (!argument.empty() && argument.front() == '-') {
            throw std::invalid_argument(std::format("unknown option: {}", argument));
        } else {
            options.file = argument;
        }
    }

    return options;
}

void PrintEngines(const std::vector<Script::EngineInfo>& engines) {
    std::println("embedded scripting engines:");
    for (const auto& engine : engines) {
        std::println("  {:<10} {:<12} {}", engine.name,
                     engine.available ? "available" : "unavailable", engine.version);
    }
}

/// Exercises the op layer through its coroutine interface -- exactly the way a
/// script runtime will call it.
auto ExerciseOps(Ops::OpRegistry& registry, Core::Session& session) -> asio::awaitable<std::string> {
    Ops::OpContext context{session};

    const std::array<std::string, 1> text{std::string{"alpha\nbeta\ngamma"}};
    if (const auto result = co_await registry.Invoke(context, "editor.replace_all", text);
        !result.ok) {
        co_return result.error;
    }

    const auto readBack = co_await registry.Invoke(context, "editor.text", {});
    if (!readBack.ok) {
        co_return readBack.error;
    }

    co_return readBack.value;
}

// ---------------------------------------------------------------------------
// Editing checks: drive the core exactly like the UI does, without a terminal.
// ---------------------------------------------------------------------------

void Press(Core::Session& session, Core::Key kind) {
    session.Dispatch(Core::InputEvent{.kind = kind});
}

void TypeText(Core::Session& session, std::u32string_view text) {
    for (const auto codepoint : text) {
        Core::InputEvent event{.kind = Core::Key::Character};
        event.text.push_back(codepoint);
        session.Dispatch(event);
    }
}

/// Type a `:` command and press enter.
void RunCommand(Core::Session& session, std::string_view command) {
    TypeText(session, Core::DecodeUtf8(command));
    Press(session, Core::Key::Enter);
}

/// Poll a condition on the strand, yielding so detached coroutines can run.
auto WaitFor(const std::function<bool()>& predicate) -> asio::awaitable<bool> {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            co_return true;
        }
        asio::steady_timer timer{co_await asio::this_coro::executor, std::chrono::milliseconds(5)};
        co_await timer.async_wait(asio::use_awaitable);
    }
    co_return predicate();
}

auto RunEditingChecks(Async::Runtime& runtime, Core::Session& session) -> asio::awaitable<int> {
    int failures = 0;

    auto expect = [&failures](std::string_view label, bool passed, const std::string& actual) {
        if (passed) {
            std::println("  [ok]   {}", label);
        } else {
            std::println("  [FAIL] {} (got '{}')", label, actual);
            ++failures;
        }
    };

    session.SetText("");

    TypeText(session, U"i");
    TypeText(session, U"héllo 世界");
    Press(session, Core::Key::Enter);
    TypeText(session, U"second");
    Press(session, Core::Key::Escape);
    expect("insert: text, UTF-8 and a new line", session.Text() == "héllo 世界\nsecond",
           session.Text());

    TypeText(session, U"x");
    expect("normal: x deletes the character under the cursor",
           session.Text() == "héllo 世界\nsecon", session.Text());

    TypeText(session, U"dd");
    expect("normal: dd deletes the current line", session.Text() == "héllo 世界", session.Text());

    TypeText(session, U"o");
    TypeText(session, U"third");
    Press(session, Core::Key::Escape);
    expect("normal: o opens a line below and enters insert",
           session.Text() == "héllo 世界\nthird", session.Text());

    TypeText(session, U"A");
    Press(session, Core::Key::Backspace);
    TypeText(session, U"d");
    Press(session, Core::Key::Escape);
    expect("insert: backspace trims one codepoint", session.Text() == "héllo 世界\nthird",
           session.Text());

    TypeText(session, U"G");
    const bool onLastLine = session.Snapshot().cursor.row == 1U;
    TypeText(session, U"gg");
    const bool onFirstLine = session.Snapshot().cursor.row == 0U;
    expect("normal: G / gg jump to the last / first line", onLastLine && onFirstLine,
           std::format("last={} first={}", onLastLine, onFirstLine));

    // Word motions and counts.
    session.SetText("one two three\nfour five");
    TypeText(session, U"w");
    {
        const auto cursor = session.Snapshot().cursor;
        expect("normal: w jumps to the next word", cursor.row == 0 && cursor.column == 4,
               std::format("row={} column={}", cursor.row + 1, cursor.column + 1));
    }

    TypeText(session, U"dw");
    expect("normal: dw deletes through the next word", session.Text() == "one three\nfour five",
           session.Text());

    session.SetText("l1\nl2\nl3\nl4");
    TypeText(session, U"3dd");
    expect("normal: 3dd deletes three lines", session.Text() == "l4", session.Text());

    // Visual selection: the anchor is set on entry, the cursor drives the edge.
    session.SetText("abcdef");
    TypeText(session, U"vll");
    const auto selectionState = session.Snapshot();
    const bool selecting = selectionState.hasSelection && !selectionState.selectionLinewise &&
                           selectionState.selectionBegin.row == 0 &&
                           selectionState.selectionBegin.column == 0 &&
                           selectionState.selectionEnd.row == 0 &&
                           selectionState.selectionEnd.column == 2;
    TypeText(session, U"d");
    expect("visual: v + ll + d deletes the selection", selecting && session.Text() == "def",
           session.Text());

    session.SetText("alpha\nbeta");
    TypeText(session, U"yy");
    TypeText(session, U"p");
    expect("normal: yy + p duplicates the current line", session.Text() == "alpha\nalpha\nbeta",
           session.Text());

    // Tabs stay real characters in the buffer; only the renderer expands them.
    session.SetText("");
    TypeText(session, U"i");
    Press(session, Core::Key::Tab);
    TypeText(session, U"x");
    Press(session, Core::Key::Escape);
    expect("insert: Tab stores a real tab character", session.Text() == "\tx", session.Text());

    // Clipboard: Ctrl-C / Ctrl-V round-trip through the system clipboard, so the
    // probe saves and restores whatever the user had on it.
    const auto previousClipboard = Platform::ReadClipboardText();

    const bool stored = Platform::WriteClipboardText("clavix clipboard probe");
    expect("clipboard: UTF-8 round-trip through the system clipboard",
           stored && Platform::ReadClipboardText() == "clavix clipboard probe",
           Platform::ReadClipboardText());

    session.SetText("");
    TypeText(session, U"i");
    Press(session, Core::Key::Paste);
    Press(session, Core::Key::Escape);
    expect("clipboard: Ctrl-V pastes into insert mode",
           session.Text() == "clavix clipboard probe", session.Text());

    session.SetText("abcdef");
    TypeText(session, U"llvl");
    Press(session, Core::Key::Paste);
    expect("clipboard: Ctrl-V replaces the visual selection",
           session.Text() == "abclavix clipboard probeef", session.Text());

    session.SetText("copy this line");
    Press(session, Core::Key::Copy);
    expect("clipboard: Ctrl-C copies the current line",
           Platform::ReadClipboardText() == "copy this line\n", Platform::ReadClipboardText());

    // Put the user's own clipboard content back; the probe is over.
    (void)Platform::WriteClipboardText(previousClipboard);

    // Command line: refusal on a modified buffer, then a clean quit.
    bool quitRequested = false;
    session.SetQuitHandler([&quitRequested] { quitRequested = true; });

    TypeText(session, U"i");
    TypeText(session, U"dirty");
    Press(session, Core::Key::Escape);

    RunCommand(session, ":q");
    expect("command: :q refuses to quit a modified buffer",
           !quitRequested && session.Snapshot().status.starts_with("E37"),
           session.Snapshot().status);

    RunCommand(session, ":wq");
    expect("command: :wq without a file name reports E32",
           !quitRequested && session.Snapshot().status.starts_with("E32"),
           session.Snapshot().status);

    const auto quit = Core::ParseCommand("q");
    const auto writeQuit = Core::ParseCommand("wq");
    const auto force = Core::ParseCommand("q!");
    const auto bogus = Core::ParseCommand("frobnicate");
    expect("command: parser maps q/wq/q! and rejects unknown words",
           quit.kind == Core::CommandKind::Quit && writeQuit.kind == Core::CommandKind::WriteQuit &&
               force.kind == Core::CommandKind::ForceQuit && !bogus.error.empty(),
           std::format("q={} wq={} q!={} bogus='{}'", static_cast<int>(quit.kind),
                       static_cast<int>(writeQuit.kind), static_cast<int>(force.kind),
                       bogus.error));

    session.SetText("clean");
    RunCommand(session, ":q");
    expect("command: :q quits a clean buffer", quitRequested, "quit handler not called");

    // End to end: `:wq` must write through asio, then quit.
    const auto tempPath = std::filesystem::temp_directory_path() / "clavix-selftest-edit.txt";
    std::error_code removeError;
    std::filesystem::remove(tempPath, removeError);

    {
        bool quitAfterWrite = false;
        Core::Session writer{runtime, tempPath};
        writer.SetQuitHandler([&quitAfterWrite] { quitAfterWrite = true; });

        co_await writer.OpenFile();
        TypeText(writer, U"i");
        TypeText(writer, U"written by clavix");
        Press(writer, Core::Key::Escape);
        RunCommand(writer, ":wq");

        // The quit handler is the last thing the save coroutine does, so once it
        // fires the write is finished and the coroutine has returned.
        const bool finished = co_await WaitFor([&quitAfterWrite] { return quitAfterWrite; });
        std::string written;
        if (finished) {
            written = co_await Async::ReadTextFile(tempPath.string());
        }
        expect("command: :wq writes the file through asio and quits",
               finished && written == "written by clavix", written);

        std::filesystem::remove(tempPath, removeError);
    }

    co_return failures;
}

// ---------------------------------------------------------------------------
// Canvas: one frame drawn with no terminal attached, plus the invariants the
// front-end will rely on.
// ---------------------------------------------------------------------------

void PrintCanvasDemo() {
    using Ui::Canvas;
    using Ui::Color;
    using Ui::Point;
    using Ui::Rect;
    using Ui::Size;
    using Ui::Style;
    using Ui::TextAttribute;

    constexpr std::size_t kWidth = 60;
    constexpr std::size_t kHeight = 14;

    const auto background = Color::Rgb(20, 22, 28);
    const auto ink = Color::Rgb(214, 220, 230);
    const auto muted = Color::Rgb(120, 130, 148);
    const auto accent = Color::Rgb(120, 205, 220);

    Canvas canvas{Size{.columns = kWidth, .rows = kHeight}};
    canvas.Clear(Style::Default().WithBackground(background));

    const auto barStyle = Style::Default()
                              .WithForeground(Color::Rgb(244, 248, 255))
                              .WithBackground(Color::Rgb(56, 70, 122))
                              .WithAttribute(TextAttribute::Bold);
    canvas.FillRect(Rect{.column = 0, .row = 0, .width = kWidth, .height = 1}, " ", barStyle);
    canvas.DrawString(Point{.column = 2, .row = 0}, "clavix  ·  canvas", barStyle);

    const auto frameStyle = Style::Default().WithForeground(Color::Rgb(74, 86, 108));
    canvas.FillRect(Rect{.column = 1, .row = 2, .width = kWidth - 2, .height = 1}, "─",
                    frameStyle);
    canvas.FillRect(Rect{.column = 1, .row = kHeight - 3, .width = kWidth - 2, .height = 1},
                    "─", frameStyle);
    for (std::size_t row = 3; row < kHeight - 3; ++row) {
        canvas.FillRect(Rect{.column = 1, .row = row, .width = 1, .height = 1}, "│", frameStyle);
        canvas.FillRect(Rect{.column = kWidth - 2, .row = row, .width = 1, .height = 1}, "│",
                        frameStyle);
    }
    canvas.DrawString(Point{.column = 1, .row = 2}, "┌", frameStyle);
    canvas.DrawString(Point{.column = kWidth - 2, .row = 2}, "┐", frameStyle);
    canvas.DrawString(Point{.column = 1, .row = kHeight - 3}, "└", frameStyle);
    canvas.DrawString(Point{.column = kWidth - 2, .row = kHeight - 3}, "┘", frameStyle);

    canvas.DrawString(Point{.column = 4, .row = 4}, "一个格子 = 一个可寻址单元",
                    Style::Default().WithForeground(ink));
    canvas.DrawString(Point{.column = 4, .row = 5}, "宽字符占两格：世界 · 编辑器 · 对齐",
                    Style::Default().WithForeground(accent));
    canvas.DrawString(Point{.column = 4, .row = 6}, "组合重音 e + ́  ·  制表符在排版层展开",
                    Style::Default().WithForeground(ink));

    const auto swatch = [&canvas](std::size_t column, Color color) {
        canvas.FillRect(Rect{.column = column, .row = 8, .width = 8, .height = 1}, " ",
                        Style::Default().WithBackground(color));
    };
    swatch(4, Color::Rgb(214, 88, 96));
    swatch(13, Color::Rgb(226, 170, 72));
    swatch(22, Color::Rgb(104, 186, 128));
    swatch(31, Color::Rgb(96, 148, 224));
    canvas.DrawString(Point{.column = 41, .row = 8}, "前景 / 背景色",
                    Style::Default().WithForeground(muted));

    const auto statusStyle = Style::Default()
                                 .WithForeground(Color::Rgb(226, 232, 240))
                                 .WithBackground(Color::Rgb(38, 44, 58));
    canvas.FillRect(Rect{.column = 0, .row = kHeight - 1, .width = kWidth, .height = 1}, " ",
                    statusStyle);
    canvas.DrawString(Point{.column = 1, .row = kHeight - 1}, " NORMAL ",
                    statusStyle.WithAttribute(TextAttribute::Reverse));
    canvas.DrawString(Point{.column = 9, .row = kHeight - 1}, "canvas-demo", statusStyle);
    canvas.DrawString(Point{.column = kWidth - 14, .row = kHeight - 1}, "1:1  ─  60x14 ", statusStyle);

    canvas.SetCursor(Point{.column = 6, .row = 6});

    const auto changed = canvas.Present();
    std::print("{}", Ui::ToAnsi(canvas));
    std::println("canvas: {}x{} cells, first frame damage {}x{} at ({},{}), cursor at {},{}",
                 kWidth, kHeight, changed.width, changed.height, changed.column, changed.row,
                 canvas.GetCursor().column, canvas.GetCursor().row);
}

auto RunCanvasChecks() -> int {
    using Ui::Canvas;
    using Ui::Color;
    using Ui::Point;
    using Ui::Rect;
    using Ui::Size;
    using Ui::Style;

    int failures = 0;

    auto expect = [&failures](std::string_view label, bool passed, const std::string& actual) {
        if (passed) {
            std::println("  [ok]   {}", label);
        } else {
            std::println("  [FAIL] {} (got '{}')", label, actual);
            ++failures;
        }
    };

    const auto plain = Style::Default();

    Canvas canvas{Size{.columns = 12, .rows = 4}};
    canvas.Clear();
    (void)canvas.Present();

    canvas.DrawString(Point{.column = 0, .row = 0}, "abc", plain);
    expect("canvas: draws text into cells",
           canvas.GetCell(Point{.column = 2, .row = 0}).text == "c",
           canvas.GetCell(Point{.column = 2, .row = 0}).text);

    canvas.DrawString(Point{.column = 0, .row = 1}, "世界", plain);
    const auto wide = canvas.GetCell(Point{.column = 0, .row = 1});
    const auto tail = canvas.GetCell(Point{.column = 1, .row = 1});
    expect("canvas: a wide cluster owns two cells",
           wide.width == 2 && wide.text == "世" && tail.width == 0 && tail.text.empty(),
           std::format("width={} tail={}", wide.width, tail.width));

    canvas.DrawString(Point{.column = 1, .row = 1}, "x", plain);
    expect("canvas: overwriting half a wide cluster blanks the whole glyph",
           canvas.GetCell(Point{.column = 0, .row = 1}).text == " " &&
               canvas.GetCell(Point{.column = 1, .row = 1}).text == "x",
           canvas.GetCell(Point{.column = 0, .row = 1}).text);

    canvas.DrawString(Point{.column = 11, .row = 2}, "界", plain);
    expect("canvas: a wide cluster at the last column degrades to a space",
           canvas.GetCell(Point{.column = 11, .row = 2}).width == 1 &&
               canvas.GetCell(Point{.column = 11, .row = 2}).text == " ",
           canvas.GetCell(Point{.column = 11, .row = 2}).text);

    canvas.DrawString(Point{.column = 10, .row = 3}, "abcdef", plain);
    expect("canvas: drawing is clipped at the surface edge",
           canvas.GetCell(Point{.column = 10, .row = 3}).text == "a" &&
               canvas.GetCell(Point{.column = 11, .row = 3}).text == "b",
           canvas.GetCell(Point{.column = 11, .row = 3}).text);

    canvas.DrawString(Point{.column = 0, .row = 2}, "R",
                    Style::Default().WithForeground(Color::Rgb(255, 0, 0)));
    expect("canvas: a cell keeps its foreground colour",
           canvas.GetCell(Point{.column = 0, .row = 2}).style.foreground ==
               Color::Rgb(255, 0, 0),
           canvas.GetCell(Point{.column = 0, .row = 2}).text);

    Canvas accents{Size{.columns = 4, .rows = 1}};
    accents.DrawString(Point{.column = 0, .row = 0}, "e\xCC\x81", plain);
    expect("canvas: a combining mark joins the previous cluster",
           accents.GetCell(Point{.column = 0, .row = 0}).text.size() == 3 &&
               accents.GetCell(Point{.column = 1, .row = 0}).text == " ",
           std::format("{} bytes", accents.GetCell(Point{.column = 0, .row = 0}).text.size()));

    expect("canvas: display width counts a wide cluster as two columns",
           Core::DisplayWidth("世界") == 4 && Core::DisplayWidth("abc") == 3,
           std::format("{} / {}", Core::DisplayWidth("世界"), Core::DisplayWidth("abc")));

    Canvas frame{Size{.columns = 6, .rows = 2}};
    frame.Clear();
    (void)frame.Present();
    frame.DrawString(Point{.column = 2, .row = 1}, "z", plain);
    const auto damage = frame.Present();
    expect("canvas: present reports only what changed",
           damage == Rect{.column = 2, .row = 1, .width = 1, .height = 1},
           std::format("{}x{} at {},{}", damage.width, damage.height, damage.column, damage.row));
    expect("canvas: a second present with no edits is empty", frame.Present().IsEmpty(),
           "expected no damage");

    Canvas resized{Size{.columns = 3, .rows = 1}};
    resized.DrawString(Point{.column = 0, .row = 0}, "abc", plain);
    (void)resized.Present();
    resized.Resize(Size{.columns = 3, .rows = 2});
    const auto afterResize = resized.Present();
    expect("canvas: resize invalidates the whole surface",
           afterResize == Rect{.column = 0, .row = 0, .width = 3, .height = 2},
           std::format("{}x{}", afterResize.width, afterResize.height));

    return failures;
}

auto RunSelfTest(Async::Runtime& runtime, Core::Session& session, Ops::OpRegistry& registry,
                 const std::vector<Script::EngineInfo>& engines) -> int {
    int failures = 0;

    PrintEngines(engines);
    for (const auto& engine : engines) {
        if (!engine.available) {
            std::println("  [FAIL] {} is linked but not usable", engine.name);
            ++failures;
        }
    }

    const auto settings = Config::DefaultConfig();
    std::string configError;
    if (const auto parsed = Config::ParseJson(Config::SerializeJson(settings), configError)) {
        std::println("config: round-trip ok (tab_width={})", parsed->editor.tabWidth);
    } else {
        std::println("config: [FAIL] {}", configError);
        ++failures;
    }

    const auto initialize = Lsp::MakeInitializeRequest(1, "file:///c%3A/work");
    const auto framed = Lsp::FrameMessage(initialize);
    std::println("lsp: initialize request {} bytes, framed {} bytes", initialize.size(),
                 framed.size());
    if (initialize.empty() || !framed.starts_with("Content-Length:")) {
        std::println("lsp: [FAIL] framing looks wrong");
        ++failures;
    }

    const auto text = runtime.AwaitSync(ExerciseOps(registry, session));
    if (text == "alpha\nbeta\ngamma") {
        std::println("ops: {} operation(s) registered, round-trip ok ({} bytes)", registry.Size(),
                     text.size());
    } else {
        std::println("ops: [FAIL] got unexpected text: {}", text);
        ++failures;
    }

    std::println("canvas:");
    failures += RunCanvasChecks();

    std::println("editing:");
    failures += runtime.AwaitSync(RunEditingChecks(runtime, session));

    std::println();
    if (failures == 0) {
        std::println("selftest: OK");
        return 0;
    }
    std::println("selftest: {} failure(s)", failures);
    return 1;
}

} // namespace

int main(int argc, char** argv) {
    CliOptions options;
    try {
        options = ParseCli(argc, argv);
    } catch (const std::invalid_argument& error) {
        std::println(stderr, "{}", error.what());
        return 2;
    }

    if (options.showHelp) {
        PrintUsage();
        return 0;
    }
    if (options.showVersion) {
        std::println("{} {}", kProgramName, kVersion);
        return 0;
    }
    if (options.canvasDemo) {
        PrintCanvasDemo();
        return 0;
    }

    auto engines = Script::ProbeEngines();
    if (options.showEngines) {
        PrintEngines(engines);
        return 0;
    }

    Platform::StartLogging(Platform::DefaultLogPath());

    try {
        Async::Runtime runtime;

        auto settings = Config::DefaultConfig();
        if (!options.config.empty()) {
            settings = runtime.AwaitSync(Config::Load(options.config));
        }
        LOG_INFO(quill::Frontend::get_logger("clavix"), "workers={} theme={}",
                 runtime.WorkerCount(), settings.editor.theme);

        Core::Session session{runtime, options.file};
        Ops::OpRegistry registry;
        Ops::RegisterBuiltinOps(registry);

        if (options.selfTest) {
            const auto status = RunSelfTest(runtime, session, registry, engines);
            runtime.Stop();
            Platform::StopLogging();
            return status;
        }

        if (!options.file.empty()) {
            runtime.AwaitSync(session.OpenFile());
        }

        Ui::App application{runtime, session, registry, std::move(engines)};
        application.Run();

        runtime.Stop();
    } catch (const std::exception& error) {
        std::println(stderr, "fatal: {}", error.what());
        Platform::StopLogging();
        return 1;
    }

    Platform::StopLogging();
    return 0;
}
