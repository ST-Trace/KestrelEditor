#include "kestrel/lsp/Protocol.hpp"

#include <format>
#include <glaze/glaze.hpp>

template <>
struct glz::meta<Kestrel::Lsp::Position> {
    using T = Kestrel::Lsp::Position;
    static constexpr auto value = glz::object("line", &T::line, "character", &T::character);
};

template <>
struct glz::meta<Kestrel::Lsp::Range> {
    using T = Kestrel::Lsp::Range;
    static constexpr auto value = glz::object("start", &T::start, "end", &T::end);
};

template <>
struct glz::meta<Kestrel::Lsp::ClientInfo> {
    using T = Kestrel::Lsp::ClientInfo;
    static constexpr auto value = glz::object("name", &T::name, "version", &T::version);
};

template <>
struct glz::meta<Kestrel::Lsp::TextDocumentCapabilities> {
    using T = Kestrel::Lsp::TextDocumentCapabilities;
    static constexpr auto value = glz::object("synchronization", &T::synchronization, "hover",
                                              &T::hover, "completion", &T::completion);
};

template <>
struct glz::meta<Kestrel::Lsp::WorkspaceCapabilities> {
    using T = Kestrel::Lsp::WorkspaceCapabilities;
    static constexpr auto value = glz::object("workspaceFolders", &T::workspaceFolders,
                                              "configuration", &T::configuration);
};

template <>
struct glz::meta<Kestrel::Lsp::ClientCapabilities> {
    using T = Kestrel::Lsp::ClientCapabilities;
    static constexpr auto value =
        glz::object("textDocument", &T::textDocument, "workspace", &T::workspace);
};

template <>
struct glz::meta<Kestrel::Lsp::InitializeParams> {
    using T = Kestrel::Lsp::InitializeParams;
    static constexpr auto value =
        glz::object("processId", &T::processId, "rootUri", &T::rootUri, "clientInfo",
                    &T::clientInfo, "capabilities", &T::capabilities);
};

namespace Kestrel::Lsp {

auto MakeInitializeRequest(std::int32_t id, std::string_view rootUri) -> std::string {
    InitializeParams params{};
    params.processId = 0; // no attach: the server must not treat us as a debuggee
    params.rootUri = std::string{rootUri};

    std::string paramsJson;
    const auto status = glz::write_json(params, paramsJson);
    if (status.ec != glz::error_code::none || paramsJson.empty()) {
        return {};
    }

    return std::format(R"({{"jsonrpc":"2.0","id":{},"method":"initialize","params":{}}})", id,
                       paramsJson);
}

auto FrameMessage(std::string_view payload) -> std::string {
    return std::format("Content-Length: {}\r\n\r\n{}", payload.size(), payload);
}

auto ParsePosition(std::string_view json) -> std::optional<Position> {
    Position value{};
    if (const auto status = glz::read_json(value, json); status.ec != glz::error_code::none) {
        return std::nullopt;
    }
    return value;
}

} // namespace Kestrel::Lsp
