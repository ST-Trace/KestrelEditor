#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Kestrel::Core {

/// Ex commands understood by the command line.
enum class CommandKind : std::uint8_t {
    /// Empty line or a line that only holds whitespace.
    None,
    Quit,
    ForceQuit,
    Write,
    WriteQuit,
    /// `wq!` / `x!`: same as WriteQuit, the force flag is accepted for muscle
    /// memory and does not change behaviour yet.
    WriteQuitForce,
    Help,
};

struct Command {
    CommandKind kind{CommandKind::None};
    /// File name for `:w <path>` / `:wq <path>`.
    std::string argument;
    /// Non-empty when the line is not a command.
    std::string error;
};

/// Parse one command line (without the leading `:`).
///
/// Pure and dependency free, so the command table can be unit tested without a
/// terminal.
[[nodiscard]] auto ParseCommand(std::string_view line) -> Command;

/// One-line key reference shown by `:help`.
[[nodiscard]] auto HelpText() -> std::string_view;

} // namespace Kestrel::Core
