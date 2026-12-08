#include "kestrel/async/FileIO.hpp"

#include <array>
#include <system_error>

namespace Kestrel::Async {

namespace {
constexpr std::size_t kReadChunk = 64U * 1024U;
} // namespace

auto ReadTextFile(std::string_view path) -> asio::awaitable<std::string> {
    const auto executor = co_await asio::this_coro::executor;

    // asio::stream_file only takes a std::string here; a filesystem::path
    // argument does not compile against this interface.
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

auto WriteTextFile(std::string_view path, std::string_view contents) -> asio::awaitable<void> {
    const auto executor = co_await asio::this_coro::executor;

    // Operators of file_base::flags are not defined for the enum, or-ing the
    // enumerators yields int; convert once instead of casting at each site.
    const auto openFlags = static_cast<asio::file_base::flags>(
        asio::file_base::write_only | asio::file_base::create | asio::file_base::truncate);

    asio::stream_file file(executor, std::string{path}, openFlags);

    co_await asio::async_write(
        file, asio::buffer(contents.data(), contents.size()), asio::use_awaitable);

    std::error_code error;
    file.close(error);
    if (error) {
        throw std::system_error{error, "close " + std::string{path}};
    }
}

} // namespace Kestrel::Async
