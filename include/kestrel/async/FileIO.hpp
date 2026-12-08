#pragma once

#include <asio.hpp>

#include <string>
#include <string_view>

namespace Kestrel::Async {

/// Read a whole file with asio's file I/O, never blocking the UI thread.
/// Throws std::system_error on failure.
[[nodiscard]] auto ReadTextFile(std::string_view path) -> asio::awaitable<std::string>;

/// Write a whole file, creating or truncating it.
/// Throws std::system_error on failure.
auto WriteTextFile(std::string_view path, std::string_view contents) -> asio::awaitable<void>;

} // namespace Kestrel::Async
