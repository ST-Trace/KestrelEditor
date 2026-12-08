#pragma once

#include <asio.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kestrel::core {
class session;
}

namespace kestrel::ops {

/// Everything a host operation is allowed to touch. Script runtimes get an
/// op_context, never the editor itself, which is what makes capability checks
/// and sandboxing possible without changing the call sites.
struct op_context {
    core::session& session;
};

struct op_result {
    bool ok{true};
    std::string value;
    std::string error;
};

struct op_descriptor {
    std::string name;
    std::string signature;
    std::string summary;
};

/// The operation layer: the single API surface shared by the TUI, the WASM
/// fast layer and the dynamic-language scripting layer.
class registry {
public:
    using handler =
        std::function<asio::awaitable<op_result>(op_context&, std::span<const std::string> args)>;

    void add(op_descriptor descriptor, handler fn);

    [[nodiscard]] auto invoke(op_context& context, std::string_view name,
                              std::span<const std::string> args) -> asio::awaitable<op_result>;

    [[nodiscard]] auto descriptors() const noexcept -> const std::vector<op_descriptor>& {
        return m_descriptors;
    }
    [[nodiscard]] auto contains(std::string_view name) const -> bool;
    [[nodiscard]] auto size() const noexcept -> std::size_t { return m_descriptors.size(); }

private:
    std::vector<op_descriptor> m_descriptors;
    std::vector<handler> m_handlers;
};

/// Registers the built-in editor operations.
void register_builtin_ops(registry& target);

} // namespace kestrel::ops
