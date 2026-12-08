#include "kestrel/script/ScriptRuntime.hpp"

#include <format>
#include <string>
#include <vector>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <quickjs.h>

#include <pocketpy.h>
#include <pocketpy/config.h>

#include <wasm_export.h>

namespace Kestrel::Script {

namespace {

auto ProbeLua() -> EngineInfo {
    lua_State* state = luaL_newstate();
    if (state == nullptr) {
        return {.kind = EngineKind::Lua, .name = "lua", .version = {}, .available = false};
    }

    luaL_openlibs(state);
    const std::string version = LUA_RELEASE;
    lua_close(state);

    return {.kind = EngineKind::Lua, .name = "lua", .version = version, .available = true};
}

auto ProbeQuickJs() -> EngineInfo {
    JSRuntime* state = JS_NewRuntime();
    if (state == nullptr) {
        return {.kind = EngineKind::QuickJs, .name = "quickjs", .version = {}, .available = false};
    }

    JSContext* context = JS_NewContext(state);
    const std::string version =
        std::format("{}.{}.{}", QJS_VERSION_MAJOR, QJS_VERSION_MINOR, QJS_VERSION_PATCH);

    if (context != nullptr) {
        JS_FreeContext(context);
    }
    JS_FreeRuntime(state);

    return {
        .kind = EngineKind::QuickJs, .name = "quickjs", .version = version, .available = true};
}

auto ProbePocketPy() -> EngineInfo {
    py_initialize();
    const std::string version = PK_VERSION;
    py_finalize();

    return {
        .kind = EngineKind::PocketPy, .name = "pocketpy", .version = version, .available = true};
}

auto ProbeWamr() -> EngineInfo {
    RuntimeInitArgs initArgs{};
    initArgs.mem_alloc_type = Alloc_With_System_Allocator;

    if (!wasm_runtime_full_init(&initArgs)) {
        return {.kind = EngineKind::Wasm, .name = "wamr", .version = {}, .available = false};
    }

    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    std::uint32_t patch = 0;
    wasm_runtime_get_version(&major, &minor, &patch);
    wasm_runtime_destroy();

    return {.kind = EngineKind::Wasm,
            .name = "wamr",
            .version = std::format("{}.{}.{}", major, minor, patch),
            .available = true};
}

} // namespace

auto ProbeEngines() -> std::vector<EngineInfo> {
    std::vector<EngineInfo> engines;
    engines.reserve(4);
    engines.push_back(ProbeLua());
    engines.push_back(ProbeQuickJs());
    engines.push_back(ProbePocketPy());
    engines.push_back(ProbeWamr());
    return engines;
}

} // namespace Kestrel::Script
