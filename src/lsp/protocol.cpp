#include "kestrel/lsp/protocol.hpp"

#include <format>
#include <glaze/glaze.hpp>

template <>
struct glz::meta<kestrel::lsp::position> {
    using T = kestrel::lsp::position;
    static constexpr auto value = glz::object("line", &T::line, "character", &T::character);
};

template <>
struct glz::meta<kestrel::lsp::range> {
    using T = kestrel::lsp::range;
    static constexpr auto value = glz::object("start", &T::start, "end", &T::end);
};

template <>
struct glz::meta<kestrel::lsp::client_info> {
    using T = kestrel::lsp::client_info;
    static constexpr auto value = glz::object("name", &T::name, "version", &T::version);
};

template <>
struct glz::meta<kestrel::lsp::text_document_capabilities> {
    using T = kestrel::lsp::text_document_capabilities;
    static constexpr auto value = glz::object("synchronization", &T::synchronization, "hover",
                                              &T::hover, "completion", &T::completion);
};

template <>
struct glz::meta<kestrel::lsp::workspace_capabilities> {
    using T = kestrel::lsp::workspace_capabilities;
    static constexpr auto value = glz::object("workspaceFolders", &T::workspace_folders,
                                              "configuration", &T::configuration);
};

template <>
struct glz::meta<kestrel::lsp::client_capabilities> {
    using T = kestrel::lsp::client_capabilities;
    static constexpr auto value =
        glz::object("textDocument", &T::text_document, "workspace", &T::workspace);
};

template <>
struct glz::meta<kestrel::lsp::initialize_params> {
    using T = kestrel::lsp::initialize_params;
    static constexpr auto value =
        glz::object("processId", &T::process_id, "rootUri", &T::root_uri, "clientInfo",
                    &T::client_info, "capabilities", &T::capabilities);
};

namespace kestrel::lsp {

auto make_initialize_request(std::int32_t id, std::string_view root_uri) -> std::string {
    initialize_params params{};
    params.process_id = 0; // no attach: the server must not treat us as a debuggee
    params.root_uri = std::string{root_uri};

    std::string params_json;
    const auto status = glz::write_json(params, params_json);
    if (status.ec != glz::error_code::none || params_json.empty()) {
        return {};
    }

    const auto request = std::format(
        R"({{"jsonrpc":"2.0","id":{},"method":"initialize","params":{}}})", id, params_json);
    return request;
}

auto frame_message(std::string_view payload) -> std::string {
    return std::format("Content-Length: {}\r\n\r\n{}", payload.size(), payload);
}

auto parse_position(std::string_view json) -> std::optional<position> {
    position value{};
    if (const auto status = glz::read_json(value, json); status.ec != glz::error_code::none) {
        return std::nullopt;
    }
    return value;
}

} // namespace kestrel::lsp
