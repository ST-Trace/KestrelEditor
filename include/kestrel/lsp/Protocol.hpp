#pragma once

#include <asio.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Kestrel::Lsp {

/// A small, glaze-serialised subset of the LSP protocol: enough to talk to a
/// language server over a pipe. The full specification is generated later from
/// the meta model files; these types only cover what the skeleton uses.
struct Position {
    std::int32_t line{0};
    std::int32_t character{0};
};

struct Range {
    Position start;
    Position end;
};

struct TextDocumentIdentifier {
    std::string uri;
};

struct ClientInfo {
    std::string name{"KestrelEditor"};
    std::string version{"0.1.0"};
};

struct TextDocumentCapabilities {
    bool synchronization{true};
    bool hover{true};
    bool completion{false};
};

struct WorkspaceCapabilities {
    bool workspaceFolders{false};
    bool configuration{false};
};

struct ClientCapabilities {
    TextDocumentCapabilities textDocument;
    WorkspaceCapabilities workspace;
};

struct InitializeParams {
    std::int32_t processId{0};
    std::string rootUri;
    ClientInfo clientInfo;
    ClientCapabilities capabilities;
};

/// Build the JSON payload of an `initialize` request.
[[nodiscard]] auto MakeInitializeRequest(std::int32_t id, std::string_view rootUri) -> std::string;

/// Wrap a JSON payload in the LSP base protocol framing (Content-Length header).
[[nodiscard]] auto FrameMessage(std::string_view payload) -> std::string;

/// Parse a `position` object out of an arbitrary JSON document.
[[nodiscard]] auto ParsePosition(std::string_view json) -> std::optional<Position>;

} // namespace Kestrel::Lsp
