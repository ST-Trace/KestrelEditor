#pragma once

#include <asio.hpp>

#include <string>
#include <string_view>

namespace kestrel::async {

/// Read a whole file with asio's file I/O, never blocking the UI thread.
/// Throws std::system_error on failure.
[[nodiscard]] auto read_text_file(std::string_view path) -> asio::awaitable<std::string>;

/// Write a whole file, creating or truncating it.
/// Throws std::system_error on failure.
auto write_text_file(std::string_view path, std::string_view contents) -> asio::awaitable<void>;

/// True when the path exists and is a regular file (cheap, synchronous probe
/// used for CLI argument validation only).
[[nodiscard]] auto is_regular_file(std::string_view path) -> bool;

} // namespace kestrel::async
