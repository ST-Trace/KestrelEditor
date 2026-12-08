#pragma once

#include <asio.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kestrel::config {

struct editor_options {
    std::string theme{"kestrel-dark"};
    std::int32_t tab_width{4};
    bool line_numbers{true};
    bool relative_numbers{false};
};

struct runtime_options {
    /// 0 means "derive from the CPU count".
    std::int32_t worker_threads{0};
    bool log_to_file{true};
};

struct lsp_options {
    bool enabled{false};
    std::string command{"clangd"};
    std::vector<std::string> arguments{"--background-index"};
};

struct script_options {
    bool enabled{false};
    std::string default_engine{"lua"};
    std::vector<std::string> module_paths{};
    /// Directory scanned for .wasm operation modules.
    std::string wasm_module_dir{"plugins"};
};

/// On-disk configuration, serialised with glaze.
struct document {
    std::string name{"default"};
    editor_options editor;
    runtime_options runtime;
    lsp_options lsp;
    script_options script;
};

[[nodiscard]] auto default_config() -> document;

/// @param error filled in when the JSON cannot be read.
[[nodiscard]] auto parse_json(std::string_view json, std::string& error) -> std::optional<document>;

[[nodiscard]] auto serialize_json(const document& value) -> std::string;

/// Read a config file through asio; a missing file yields the defaults.
[[nodiscard]] auto load(const std::filesystem::path& path) -> asio::awaitable<document>;

auto save(const std::filesystem::path& path, const document& value) -> asio::awaitable<void>;

} // namespace kestrel::config
