#include "kestrel/config/Config.hpp"

#include "kestrel/async/FileIO.hpp"

#include <glaze/glaze.hpp>

#include <system_error>

template <>
struct glz::meta<Kestrel::Config::EditorOptions> {
    using T = Kestrel::Config::EditorOptions;
    static constexpr auto value = glz::object("theme", &T::theme, "tab_width", &T::tabWidth,
                                              "line_numbers", &T::lineNumbers, "relative_numbers",
                                              &T::relativeNumbers);
};

template <>
struct glz::meta<Kestrel::Config::RuntimeOptions> {
    using T = Kestrel::Config::RuntimeOptions;
    static constexpr auto value = glz::object("worker_threads", &T::workerThreads, "log_to_file",
                                              &T::logToFile);
};

template <>
struct glz::meta<Kestrel::Config::LspOptions> {
    using T = Kestrel::Config::LspOptions;
    static constexpr auto value = glz::object("enabled", &T::enabled, "command", &T::command,
                                              "arguments", &T::arguments);
};

template <>
struct glz::meta<Kestrel::Config::ScriptOptions> {
    using T = Kestrel::Config::ScriptOptions;
    static constexpr auto value = glz::object("enabled", &T::enabled, "default_engine",
                                              &T::defaultEngine, "module_paths", &T::modulePaths,
                                              "wasm_module_dir", &T::wasmModuleDir);
};

template <>
struct glz::meta<Kestrel::Config::Document> {
    using T = Kestrel::Config::Document;
    static constexpr auto value = glz::object("name", &T::name, "editor", &T::editor, "runtime",
                                              &T::runtime, "lsp", &T::lsp, "script", &T::script);
};

namespace Kestrel::Config {

auto DefaultConfig() -> Document {
    return Document{};
}

auto ParseJson(std::string_view json, std::string& error) -> std::optional<Document> {
    Document value{};

    constexpr auto settings = glz::opts{.error_on_unknown_keys = false};
    if (const auto status = glz::read<settings>(value, json); status.ec != glz::error_code::none) {
        error = glz::format_error(status, json);
        return std::nullopt;
    }

    return value;
}

auto SerializeJson(const Document& value) -> std::string {
    std::string output;
    constexpr auto settings = glz::opts{.prettify = true};
    static_cast<void>(glz::write<settings>(value, output));
    if (output.empty()) {
        output = "{}";
    }
    return output;
}

auto Load(const std::filesystem::path& path) -> asio::awaitable<Document> {
    std::error_code statusError;
    if (!std::filesystem::exists(path, statusError)) {
        co_return DefaultConfig();
    }

    std::string contents = co_await Async::ReadTextFile(path.string());

    std::string error;
    if (auto parsed = ParseJson(contents, error)) {
        co_return *parsed;
    }

    throw std::system_error{std::make_error_code(std::errc::invalid_argument),
                            "config " + path.string() + ": " + error};
}

auto Save(const std::filesystem::path& path, const Document& value) -> asio::awaitable<void> {
    co_await Async::WriteTextFile(path.string(), SerializeJson(value));
}

} // namespace Kestrel::Config
