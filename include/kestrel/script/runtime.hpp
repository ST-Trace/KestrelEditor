#pragma once

#include "kestrel/ops/registry.hpp"

#include <asio.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kestrel::script {

/// The two script tiers Kestrel supports.
///
///   * wasm     -- the fast operation tier: WASM modules compiled ahead of time,
///                 driven through WAMR with batched host calls so a whole edit
///                 is one crossing instead of one call per character;
///   * the rest -- the embeddable-language tier: lua / quickjs / pocketpy,
///                 interpreters kept around for configuration and plugins that
///                 do not need WASM speed.
enum class engine_kind : std::uint8_t { lua, quickjs, pocketpy, wasm };

[[nodiscard]] constexpr auto engine_name(engine_kind kind) noexcept -> std::string_view {
    switch (kind) {
        case engine_kind::lua:
            return "lua";
        case engine_kind::quickjs:
            return "quickjs";
        case engine_kind::pocketpy:
            return "pocketpy";
        case engine_kind::wasm:
            return "wasm";
    }
    return "unknown";
}

struct engine_info {
    engine_kind kind{engine_kind::lua};
    std::string name;
    std::string version;
    bool available{false};
};

struct eval_result {
    bool ok{true};
    std::string value;
    std::string error;
};

/// One engine instance. Implementations own a single interpreter state and are
/// confined to the engine strand, so they need no internal locking.
class runtime_iface {
public:
    runtime_iface() = default;
    virtual ~runtime_iface() = default;
    runtime_iface(const runtime_iface&) = delete;
    runtime_iface& operator=(const runtime_iface&) = delete;
    runtime_iface(runtime_iface&&) = delete;
    runtime_iface& operator=(runtime_iface&&) = delete;

    [[nodiscard]] virtual auto info() const -> const engine_info& = 0;
    virtual auto eval(std::string_view source, std::string_view chunk)
        -> asio::awaitable<eval_result> = 0;

    /// Publish the operation layer to the script as host functions. This is the
    /// only door between a script and the editor.
    virtual void bind_operations(ops::registry& registry, ops::op_context& context) = 0;
};

/// Probes every engine compiled into the binary: creates and tears down a state
/// so broken linkage fails at startup rather than at the first script run.
[[nodiscard]] auto probe_engines() -> std::vector<engine_info>;

} // namespace kestrel::script
