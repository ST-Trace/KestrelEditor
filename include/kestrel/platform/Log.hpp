#pragma once

#include <filesystem>

namespace Kestrel::Platform {

/// Where the log file lives by default (a per-user temp location, so the repo
/// stays clean).
[[nodiscard]] auto DefaultLogPath() -> std::filesystem::path;

/// Start quill's backend and route logs into a file. The TUI owns the terminal,
/// so nothing may ever write to stdout/stderr while it is running.
void StartLogging(const std::filesystem::path& logFile);

void StopLogging();

} // namespace Kestrel::Platform
