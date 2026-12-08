#include "kestrel/async/file.hpp"

#include <array>
#include <filesystem>
#include <system_error>

namespace kestrel::async {

namespace {
constexpr std::size_t kReadChunk = 64U * 1024U;
} // namespace

auto read_text_file(std::string_view path) -> asio::awaitable<std::string> {
    const auto executor = co_await asio::this_coro::executor;
    asio::stream_file file(executor, std::string{path}, asio::file_base::read_only);

    std::string contents;
    std::array<char, kReadChunk> chunk{};

    for (;;) {
        std::error_code error;
        const auto read = co_await file.async_read_some(
            asio::buffer(chunk), asio::redirect_error(asio::use_awaitable, error));

        if (error == asio::error::eof) {
            break;
        }
        if (error) {
            throw std::system_error{error, "read " + std::string{path}};
        }
        contents.append(chunk.data(), read);
    }

    co_return contents;
}

auto write_text_file(std::string_view path, std::string_view contents) -> asio::awaitable<void> {
    const auto executor = co_await asio::this_coro::executor;
    const auto open_flags =
        asio::file_base::write_only | asio::file_base::create | asio::file_base::truncate;

    asio::stream_file file(executor, std::string{path}, open_flags);

    co_await asio::async_write(
        file, asio::buffer(contents.data(), contents.size()), asio::use_awaitable);

    std::error_code error;
    file.close(error);
    if (error) {
        throw std::system_error{error, "close " + std::string{path}};
    }
}

auto is_regular_file(std::string_view path) -> bool {
    std::error_code error;
    const auto status = std::filesystem::status(std::filesystem::path{path}, error);
    return !error && std::filesystem::is_regular_file(status);
}

} // namespace kestrel::async
