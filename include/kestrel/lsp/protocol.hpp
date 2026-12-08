#pragma once

#include <asio.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kestrel::lsp {

/// A small, glaze-serialised subset of the LSP protocol: enough to talk to a
/// language server over a pipe. The full specification is generated later from
/// the meta model files; these types only cover what the skeleton uses.
struct position {
    std::int32_t line{0};
    std::int32_t character{0};
};

struct range {
    position start;
    position end;
};

struct text_document_identifier {
    std::string uri;
};

struct client_info {
    std::string name{"KestrelEditor"};
    std::string version{"0.1.0"};
};

struct text_document_capabilities {
    bool synchronization{true};
    bool hover{true};
    bool completion{false};
};

struct workspace_capabilities {
    bool workspace_folders{false};
    bool configuration{false};
};

struct client_capabilities {
    text_document_capabilities text_document;
    workspace_capabilities workspace;
};

struct initialize_params {
    std::int32_t process_id{0};
    std::string root_uri;
    client_info client_info;
    client_capabilities capabilities;
};

/// Build the JSON payload of an `initialize` request.
[[nodiscard]] auto make_initialize_request(std::int32_t id, std::string_view root_uri) -> std::string;

/// Wrap a JSON payload in the LSP base protocol framing (Content-Length header).
[[nodiscard]] auto frame_message(std::string_view payload) -> std::string;

/// Parse a `position` object out of an arbitrary JSON document.
[[nodiscard]] auto parse_position(std::string_view json) -> std::optional<position>;

} // namespace kestrel::lsp
