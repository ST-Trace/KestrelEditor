cmake_minimum_required(VERSION 3.30)

project(KestrelEditor
    VERSION 0.1.0
    DESCRIPTION "Single-binary terminal text editor (TUI) with Vim-style modal editing"
    LANGUAGES C CXX
)

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------
# MSVC has no /std:c++26 switch: all C++26 work lives behind /std:c++latest,
# and CMake's MSVC module has no mapping for CXX_STANDARD 26 yet. So MSVC is
# driven by an explicit /std:c++latest below, while other compilers get the
# regular CMAKE_CXX_STANDARD 26 machinery.
if(NOT MSVC)
    set(CMAKE_CXX_STANDARD 26)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Single-file goal: link the MSVC runtime statically (/MT, /MTd) everywhere,
# third-party libraries included.
option(KESTREL_STATIC_RUNTIME "Link the MSVC runtime statically (/MT, /MTd)" ON)
if(MSVC AND KESTREL_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Keep all binaries under build/bin; multi-config generators append the
# configuration name (build/bin/Debug, build/bin/Release) automatically.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---------------------------------------------------------------------------
# Shared compile options
# ---------------------------------------------------------------------------
add_library(kestrel_build_options INTERFACE)
add_library(Kestrel::build_options ALIAS kestrel_build_options)

if(MSVC)
    # /std:c++latest is the C++26 mode of the toolset (MSVC 19.44 = VS 2022 17.14).
    target_compile_options(kestrel_build_options INTERFACE
        /std:c++latest
        /W4
        /permissive-
        /utf-8
        /Zc:__cplusplus
        /Zc:preprocessor
        /Zc:inline
        /EHsc
        /MP
        /bigobj
        # Third-party headers are exposed as SYSTEM includes; keep them quiet.
        /external:W0
        /external:anglebrackets
        # Unreferenced formal parameters are common in event callbacks.
        /wd4100
    )
    target_compile_definitions(kestrel_build_options INTERFACE
        UNICODE
        _UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        _CRT_SECURE_NO_WARNINGS
    )
else()
    target_compile_features(kestrel_build_options INTERFACE cxx_std_26)
    target_compile_options(kestrel_build_options INTERFACE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Third-party dependencies
# ---------------------------------------------------------------------------
add_subdirectory(thirdparty)

# ---------------------------------------------------------------------------
# Editor core: every layer except main()
#
#   async/    asio runtime, coroutine helpers, file IO
#   core/     buffer, editor session, view snapshots
#   ops/      operation registry exposed to scripts and the TUI
#   script/   scripting runtimes (lua, quickjs, pocketpy, wasm)
#   config/   settings model (glaze)
#   lsp/      LSP protocol model (glaze)
#   ui/       FTXUI front-end (the only layer allowed to include FTXUI)
#   platform/ logging (quill) and platform plumbing
# ---------------------------------------------------------------------------
add_library(kestrel_core STATIC
    src/async/Runtime.cpp
    src/async/FileIO.cpp
    src/core/Utf8.cpp
    src/core/Motion.cpp
    src/core/TextLayout.cpp
    src/core/TextBuffer.cpp
    src/core/Command.cpp
    src/core/Session.cpp
    src/ops/Registry.cpp
    src/ops/Builtin.cpp
    src/script/Engines.cpp
    src/config/Config.cpp
    src/lsp/Protocol.cpp
    src/ui/App.cpp
    src/platform/Log.cpp
    src/platform/Clipboard.cpp
)
add_library(Kestrel::core ALIAS kestrel_core)

target_include_directories(kestrel_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(kestrel_core
    PUBLIC Kestrel::build_options
    PRIVATE Kestrel::thirdparty)

target_compile_definitions(kestrel_core PUBLIC
    KESTREL_VERSION="${PROJECT_VERSION}")

# ---------------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------------
add_executable(KestrelEditor src/main.cpp)
target_link_libraries(KestrelEditor PRIVATE kestrel_core Kestrel::thirdparty)

set_target_properties(KestrelEditor PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
