#include "kestrel/script/runtime.hpp"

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

namespace kestrel::script {

namespace {

auto probe_lua() -> engine_info {
    lua_State* state = luaL_newstate();
    if (state == nullptr) {
        return {.kind = engine_kind::lua, .name = "lua", .version = {}, .available = false};
    }

    luaL_openlibs(state);
    const std::string version = LUA_RELEASE;
    lua_close(state);

    return {.kind = engine_kind::lua, .name = "lua", .version = version, .available = true};
}

auto probe_quickjs() -> engine_info {
    JSRuntime* state = JS_NewRuntime();
    if (state == nullptr) {
        return {.kind = engine_kind::quickjs, .name = "quickjs", .version = {}, .available = false};
    }

    JSContext* context = JS_NewContext(state);
    const std::string version =
        std::format("{}.{}.{}", QJS_VERSION_MAJOR, QJS_VERSION_MINOR, QJS_VERSION_PATCH);

    if (context != nullptr) {
        JS_FreeContext(context);
    }
    JS_FreeRuntime(state);

    return {.kind = engine_kind::quickjs, .name = "quickjs", .version = version, .available = true};
}

auto probe_pocketpy() -> engine_info {
    py_initialize();
    const std::string version = PK_VERSION;
    py_finalize();

    return {
        .kind = engine_kind::pocketpy, .name = "pocketpy", .version = version, .available = true};
}

auto probe_wamr() -> engine_info {
    RuntimeInitArgs init_args{};
    init_args.mem_alloc_type = Alloc_With_System_Allocator;

    if (!wasm_runtime_full_init(&init_args)) {
        return {.kind = engine_kind::wasm, .name = "wamr", .version = {}, .available = false};
    }

    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    std::uint32_t patch = 0;
    wasm_runtime_get_version(&major, &minor, &patch);
    wasm_runtime_destroy();

    return {.kind = engine_kind::wasm,
            .name = "wamr",
            .version = std::format("{}.{}.{}", major, minor, patch),
            .available = true};
}

} // namespace

auto probe_engines() -> std::vector<engine_info> {
    std::vector<engine_info> engines;
    engines.reserve(4);
    engines.push_back(probe_lua());
    engines.push_back(probe_quickjs());
    engines.push_back(probe_pocketpy());
    engines.push_back(probe_wamr());
    return engines;
}

} // namespace kestrel::script
