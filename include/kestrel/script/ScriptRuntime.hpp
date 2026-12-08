#pragma once

#include "kestrel/ops/Registry.hpp"

#include <asio.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Kestrel::Script {

/// The two script tiers Kestrel supports.
///
///   * Wasm     -- the fast operation tier: WASM modules compiled ahead of time,
///                 driven through WAMR with batched host calls so a whole edit
///                 is one crossing instead of one call per character;
///   * the rest -- the embeddable-language tier: lua / quickjs / pocketpy,
///                 interpreters kept around for configuration and plugins that
///                 do not need WASM speed.
enum class EngineKind : std::uint8_t { Lua, QuickJs, PocketPy, Wasm };

[[nodiscard]] constexpr auto EngineName(EngineKind kind) noexcept -> std::string_view {
    switch (kind) {
        case EngineKind::Lua:
            return "lua";
        case EngineKind::QuickJs:
            return "quickjs";
        case EngineKind::PocketPy:
            return "pocketpy";
        case EngineKind::Wasm:
            return "wasm";
    }
    return "unknown";
}

struct EngineInfo {
    EngineKind kind{EngineKind::Lua};
    std::string name;
    std::string version;
    bool available{false};
};

struct EvalResult {
    bool ok{true};
    std::string value;
    std::string error;
};

/// One engine instance. Implementations own a single interpreter state and are
/// confined to the engine strand, so they need no internal locking.
class ScriptRuntime {
public:
    ScriptRuntime() = default;
    virtual ~ScriptRuntime() = default;
    ScriptRuntime(const ScriptRuntime&) = delete;
    ScriptRuntime& operator=(const ScriptRuntime&) = delete;
    ScriptRuntime(ScriptRuntime&&) = delete;
    ScriptRuntime& operator=(ScriptRuntime&&) = delete;

    [[nodiscard]] virtual auto Info() const -> const EngineInfo& = 0;
    virtual auto Eval(std::string_view source, std::string_view chunk)
        -> asio::awaitable<EvalResult> = 0;

    /// Publish the operation layer to the script as host functions. This is the
    /// only door between a script and the editor.
    virtual void BindOperations(Ops::OpRegistry& registry, Ops::OpContext& context) = 0;
};

/// Probes every engine compiled into the binary: creates and tears down a state
/// so broken linkage fails at startup rather than at the first script run.
[[nodiscard]] auto ProbeEngines() -> std::vector<EngineInfo>;

} // namespace Kestrel::Script
