#pragma once

#include <asio.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Kestrel::Core {
class Session;
}

namespace Kestrel::Ops {

/// Everything a host operation is allowed to touch. Script runtimes get an
/// OpContext, never the editor itself, which is what makes capability checks
/// and sandboxing possible without changing the call sites.
struct OpContext {
    Core::Session& session;
};

struct OpResult {
    bool ok{true};
    std::string value;
    std::string error;
};

struct OpDescriptor {
    std::string name;
    std::string signature;
    std::string summary;
};

/// The operation layer: the single API surface shared by the TUI, the WASM
/// fast layer and the dynamic-language scripting layer.
class OpRegistry {
public:
    using Handler =
        std::function<asio::awaitable<OpResult>(OpContext&, std::span<const std::string> args)>;

    void Add(OpDescriptor descriptor, Handler handler);

    [[nodiscard]] auto Invoke(OpContext& context, std::string_view name,
                              std::span<const std::string> args) -> asio::awaitable<OpResult>;

    [[nodiscard]] auto Descriptors() const noexcept -> const std::vector<OpDescriptor>& {
        return _descriptors;
    }
    [[nodiscard]] auto Contains(std::string_view name) const -> bool;
    [[nodiscard]] auto Size() const noexcept -> std::size_t { return _descriptors.size(); }

private:
    std::vector<OpDescriptor> _descriptors;
    std::vector<Handler> _handlers;
};

/// Registers the built-in editor operations.
void RegisterBuiltinOps(OpRegistry& target);

} // namespace Kestrel::Ops
