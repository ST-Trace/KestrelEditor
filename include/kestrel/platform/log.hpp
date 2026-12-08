#pragma once

#include <filesystem>

namespace kestrel::platform {

/// Where the log file lives by default (a per-user temp location, so the repo
/// stays clean).
[[nodiscard]] auto default_log_path() -> std::filesystem::path;

/// Start quill's backend and route logs into a file. The TUI owns the terminal,
/// so nothing may ever write to stdout/stderr while it is running.
void start_logging(const std::filesystem::path& log_file);

void stop_logging();

} // namespace kestrel::platform
