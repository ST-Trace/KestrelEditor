# ---------------------------------------------------------------------------
# Third-party dependencies.
#
# Everything is built statically and links into the single KestrelEditor
# binary. Tests, examples, docs and install rules are switched off so the build
# stays small and fast.
# ---------------------------------------------------------------------------
set(KESTREL_THIRD_PARTY_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

# Mark a target's include directories as SYSTEM so /W4 in our own code does not
# drown in upstream warnings.
function(kestrel_mark_system target_name)
    if(NOT TARGET ${target_name})
        message(WARNING "kestrel_mark_system: unknown target ${target_name}")
        return()
    endif()
    get_target_property(_incs ${target_name} INTERFACE_INCLUDE_DIRECTORIES)
    if(_incs)
        set_target_properties(${target_name} PROPERTIES
            INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_incs}")
    endif()
endfunction()

# ---------------------------------------------------------------------------
# asio - header-only networking / async runtime (standalone, no Boost)
# ---------------------------------------------------------------------------
add_library(kestrel_asio INTERFACE)
add_library(Kestrel::asio ALIAS kestrel_asio)
target_include_directories(kestrel_asio SYSTEM INTERFACE
    "${KESTREL_THIRD_PARTY_DIR}/asio/include")
target_compile_definitions(kestrel_asio INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED)
if(WIN32)
    target_link_libraries(kestrel_asio INTERFACE ws2_32 mswsock)
endif()

# ---------------------------------------------------------------------------
# glaze - JSON / binary serialisation with compile-time reflection
# ---------------------------------------------------------------------------
set(glaze_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(glaze_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(glaze EXCLUDE_FROM_ALL)
kestrel_mark_system(glaze_glaze)

add_library(kestrel_glaze INTERFACE)
add_library(Kestrel::glaze ALIAS kestrel_glaze)
target_link_libraries(kestrel_glaze INTERFACE glaze::glaze)

# ---------------------------------------------------------------------------
# FTXUI - terminal UI framework (front-end only)
# ---------------------------------------------------------------------------
set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_MODULES OFF CACHE BOOL "" FORCE)
set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(FTXUI_QUIET ON CACHE BOOL "" FORCE)
add_subdirectory(ftxui EXCLUDE_FROM_ALL)
kestrel_mark_system(screen)
kestrel_mark_system(dom)
kestrel_mark_system(component)

# ---------------------------------------------------------------------------
# quill - asynchronous logging (header-only)
# ---------------------------------------------------------------------------
set(QUILL_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QUILL_BUILD_EXAMPLE_PROMETHEUS OFF CACHE BOOL "" FORCE)
set(QUILL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(QUILL_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(QUILL_BUILD_FUZZING OFF CACHE BOOL "" FORCE)
add_subdirectory(quill EXCLUDE_FROM_ALL)
kestrel_mark_system(quill)

# ---------------------------------------------------------------------------
# Lua - upstream ships no CMake, so the interpreter is compiled here.
# lua.c / luac.c / onelua.c carry their own main() and are excluded.
# ---------------------------------------------------------------------------
file(GLOB KESTREL_LUA_SOURCES CONFIGURE_DEPENDS "${KESTREL_THIRD_PARTY_DIR}/lua/*.c")
list(REMOVE_ITEM KESTREL_LUA_SOURCES
    "${KESTREL_THIRD_PARTY_DIR}/lua/lua.c"
    "${KESTREL_THIRD_PARTY_DIR}/lua/luac.c"
    "${KESTREL_THIRD_PARTY_DIR}/lua/onelua.c")

add_library(kestrel_lua STATIC ${KESTREL_LUA_SOURCES})
add_library(Kestrel::lua ALIAS kestrel_lua)
target_include_directories(kestrel_lua SYSTEM PUBLIC
    "${KESTREL_THIRD_PARTY_DIR}/lua")
set_target_properties(kestrel_lua PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE OFF)
if(MSVC)
    target_compile_options(kestrel_lua PRIVATE /W0)
    target_compile_definitions(kestrel_lua PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# ---------------------------------------------------------------------------
# quickjs-ng - JavaScript engine. Only the core library sources are compiled;
# the upstream CMake also produces qjs/qjsc executables we do not want.
# ---------------------------------------------------------------------------
add_library(kestrel_quickjs STATIC
    "${KESTREL_THIRD_PARTY_DIR}/quickjs-ng/quickjs.c"
    "${KESTREL_THIRD_PARTY_DIR}/quickjs-ng/dtoa.c"
    "${KESTREL_THIRD_PARTY_DIR}/quickjs-ng/libregexp.c"
    "${KESTREL_THIRD_PARTY_DIR}/quickjs-ng/libunicode.c")
add_library(Kestrel::quickjs ALIAS kestrel_quickjs)
target_include_directories(kestrel_quickjs SYSTEM PUBLIC
    "${KESTREL_THIRD_PARTY_DIR}/quickjs-ng")
set_target_properties(kestrel_quickjs PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE OFF)
if(MSVC)
    target_compile_options(kestrel_quickjs PRIVATE /W0)
    target_compile_definitions(kestrel_quickjs PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(kestrel_quickjs PUBLIC ${CMAKE_DL_LIBS} m Threads::Threads)
endif()

# ---------------------------------------------------------------------------
# pocketpy - Python implementation
# ---------------------------------------------------------------------------
set(PK_BUILD_STATIC_LIB ON CACHE BOOL "" FORCE)
set(PK_BUILD_SHARED_LIB OFF CACHE BOOL "" FORCE)
set(PK_BUILD_STATIC_MAIN OFF CACHE BOOL "" FORCE)
set(PK_BUILD_MODULE_PERIPHERY OFF CACHE BOOL "" FORCE)
set(PK_ENABLE_OS ON CACHE BOOL "" FORCE)
set(PK_ENABLE_THREADS ON CACHE BOOL "" FORCE)
add_subdirectory(pocketpy EXCLUDE_FROM_ALL)
kestrel_mark_system(pocketpy)

add_library(kestrel_pocketpy INTERFACE)
add_library(Kestrel::pocketpy ALIAS kestrel_pocketpy)
target_link_libraries(kestrel_pocketpy INTERFACE pocketpy)

# ---------------------------------------------------------------------------
# WAMR - WebAssembly Micro Runtime. Interpreter + fast-interp only: no AOT, no
# JIT, no WASI, since Kestrel drives host calls through the op layer instead.
# ---------------------------------------------------------------------------
set(WAMR_BUILD_INTERP 1 CACHE BOOL "" FORCE)
set(WAMR_BUILD_FAST_INTERP 1 CACHE BOOL "" FORCE)
set(WAMR_BUILD_AOT 0 CACHE BOOL "" FORCE)
set(WAMR_BUILD_JIT 0 CACHE BOOL "" FORCE)
set(WAMR_BUILD_FAST_JIT 0 CACHE BOOL "" FORCE)
set(WAMR_BUILD_LIBC_BUILTIN 1 CACHE BOOL "" FORCE)
set(WAMR_BUILD_LIBC_WASI 0 CACHE BOOL "" FORCE)
set(WAMR_BUILD_MULTI_MODULE 0 CACHE BOOL "" FORCE)
set(WAMR_BUILD_SHARED_HEAP 0 CACHE BOOL "" FORCE)
set(WAMR_BUILD_SPEC_TEST 0 CACHE BOOL "" FORCE)
add_subdirectory(wamr EXCLUDE_FROM_ALL)
kestrel_mark_system(vmlib)
if(MSVC)
    # WAMR is C with plenty of unreferenced parameters; keep our build log clean.
    target_compile_options(vmlib PRIVATE /W0)
endif()

add_library(kestrel_wamr INTERFACE)
add_library(Kestrel::wamr ALIAS kestrel_wamr)
target_link_libraries(kestrel_wamr INTERFACE vmlib)
if(MSVC)
    # WAMR's public headers declare the runtime API as dllimport for consumers.
    # We link vmlib statically, so blank the export macro out.
    target_compile_definitions(kestrel_wamr INTERFACE
        WASM_RUNTIME_API_EXTERN=
        WASM_API_EXTERN=)
endif()

# ---------------------------------------------------------------------------
# Aggregate target: link this to get every dependency.
# ---------------------------------------------------------------------------
add_library(kestrel_thirdparty INTERFACE)
add_library(Kestrel::thirdparty ALIAS kestrel_thirdparty)
target_link_libraries(kestrel_thirdparty INTERFACE
    Kestrel::asio
    Kestrel::glaze
    ftxui::ftxui
    quill::quill
    Kestrel::lua
    Kestrel::quickjs
    Kestrel::pocketpy
    Kestrel::wamr)
