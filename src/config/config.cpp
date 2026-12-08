#include "kestrel/config/config.hpp"

#include "kestrel/async/file.hpp"

#include <glaze/glaze.hpp>

#include <system_error>

template <>
struct glz::meta<kestrel::config::editor_options> {
    using T = kestrel::config::editor_options;
    static constexpr auto value = glz::object("theme", &T::theme, "tab_width", &T::tab_width,
                                              "line_numbers", &T::line_numbers, "relative_numbers",
                                              &T::relative_numbers);
};

template <>
struct glz::meta<kestrel::config::runtime_options> {
    using T = kestrel::config::runtime_options;
    static constexpr auto value = glz::object("worker_threads", &T::worker_threads, "log_to_file",
                                              &T::log_to_file);
};

template <>
struct glz::meta<kestrel::config::lsp_options> {
    using T = kestrel::config::lsp_options;
    static constexpr auto value = glz::object("enabled", &T::enabled, "command", &T::command,
                                              "arguments", &T::arguments);
};

template <>
struct glz::meta<kestrel::config::script_options> {
    using T = kestrel::config::script_options;
    static constexpr auto value =
        glz::object("enabled", &T::enabled, "default_engine", &T::default_engine, "module_paths",
                    &T::module_paths, "wasm_module_dir", &T::wasm_module_dir);
};

template <>
struct glz::meta<kestrel::config::document> {
    using T = kestrel::config::document;
    static constexpr auto value =
        glz::object("name", &T::name, "editor", &T::editor, "runtime", &T::runtime, "lsp", &T::lsp,
                    "script", &T::script);
};

namespace kestrel::config {

auto default_config() -> document {
    return document{};
}

auto parse_json(std::string_view json, std::string& error) -> std::optional<document> {
    document value{};

    constexpr auto settings = glz::opts{.error_on_unknown_keys = false};
    if (const auto status = glz::read<settings>(value, json); status.ec != glz::error_code::none) {
        error = glz::format_error(status, json);
        return std::nullopt;
    }

    return value;
}

auto serialize_json(const document& value) -> std::string {
    std::string output;
    constexpr auto settings = glz::opts{.prettify = true};
    static_cast<void>(glz::write<settings>(value, output));
    if (output.empty()) {
        output = "{}";
    }
    return output;
}

auto load(const std::filesystem::path& path) -> asio::awaitable<document> {
    std::error_code status_error;
    if (!std::filesystem::exists(path, status_error)) {
        co_return default_config();
    }

    std::string contents = co_await async::read_text_file(path.string());

    std::string error;
    if (auto parsed = parse_json(contents, error)) {
        co_return *parsed;
    }

    throw std::system_error{std::make_error_code(std::errc::invalid_argument),
                            "config " + path.string() + ": " + error};
}

auto save(const std::filesystem::path& path, const document& value) -> asio::awaitable<void> {
    co_await async::write_text_file(path.string(), serialize_json(value));
}

} // namespace kestrel::config
