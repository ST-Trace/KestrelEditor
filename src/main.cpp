#include "kestrel/async/runtime.hpp"
#include "kestrel/config/config.hpp"
#include "kestrel/core/session.hpp"
#include "kestrel/lsp/protocol.hpp"
#include "kestrel/ops/registry.hpp"
#include "kestrel/platform/log.hpp"
#include "kestrel/script/runtime.hpp"
#include "kestrel/ui/app.hpp"
#include "kestrel/version.hpp"

#include <quill/Frontend.h>
#include <quill/LogMacros.h>

#include <array>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace kestrel;

namespace {

struct cli_options {
    std::filesystem::path file;
    std::filesystem::path config;
    bool show_help{false};
    bool show_version{false};
    bool show_engines{false};
    bool self_test{false};
};

void print_usage() {
    std::println("usage: KestrelEditor [options] [file]");
    std::println();
    std::println("options:");
    std::println("  -h, --help         show this help and exit");
    std::println("  -v, --version      show version information and exit");
    std::println("  -e, --engines      list embedded scripting engines and exit");
    std::println("      --selftest     run the startup self test without the TUI");
    std::println("  -c, --config PATH  read settings from PATH (JSON)");
}

auto parse_cli(int argc, char** argv) -> cli_options {
    cli_options options;

    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};

        if (argument == "-h" || argument == "--help") {
            options.show_help = true;
        } else if (argument == "-v" || argument == "--version") {
            options.show_version = true;
        } else if (argument == "-e" || argument == "--engines") {
            options.show_engines = true;
        } else if (argument == "--selftest") {
            options.self_test = true;
        } else if (argument == "-c" || argument == "--config") {
            if (index + 1 >= argc) {
                throw std::invalid_argument("--config expects a path");
            }
            options.config = argv[++index];
        } else if (!argument.empty() && argument.front() == '-') {
            throw std::invalid_argument(std::format("unknown option: {}", argument));
        } else {
            options.file = argument;
        }
    }

    return options;
}

void print_engines(const std::vector<script::engine_info>& engines) {
    std::println("embedded scripting engines:");
    for (const auto& engine : engines) {
        std::println("  {:<10} {:<12} {}", engine.name,
                     engine.available ? "available" : "unavailable", engine.version);
    }
}

/// Exercises the op layer through its coroutine interface -- exactly the way a
/// script runtime will call it.
auto exercise_ops(ops::registry& registry, core::session& session) -> asio::awaitable<std::string> {
    ops::op_context context{session};

    const std::array<std::string, 1> text{std::string{"alpha\nbeta\ngamma"}};
    if (const auto result = co_await registry.invoke(context, "editor.replace_all", text);
        !result.ok) {
        co_return result.error;
    }

    const auto read_back = co_await registry.invoke(context, "editor.text", {});
    if (!read_back.ok) {
        co_return read_back.error;
    }

    co_return read_back.value;
}

auto run_self_test(async::runtime& runtime, core::session& session, ops::registry& registry,
                   const std::vector<script::engine_info>& engines) -> int {
    int failures = 0;

    print_engines(engines);
    for (const auto& engine : engines) {
        if (!engine.available) {
            std::println("  [FAIL] {} is linked but not usable", engine.name);
            ++failures;
        }
    }

    const auto settings = config::default_config();
    std::string config_error;
    if (const auto parsed = config::parse_json(config::serialize_json(settings), config_error)) {
        std::println("config: round-trip ok (tab_width={})", parsed->editor.tab_width);
    } else {
        std::println("config: [FAIL] {}", config_error);
        ++failures;
    }

    const auto initialize = lsp::make_initialize_request(1, "file:///c%3A/work");
    const auto framed = lsp::frame_message(initialize);
    std::println("lsp: initialize request {} bytes, framed {} bytes", initialize.size(),
                 framed.size());
    if (initialize.empty() || !framed.starts_with("Content-Length:")) {
        std::println("lsp: [FAIL] framing looks wrong");
        ++failures;
    }

    const auto text = runtime.await_sync(exercise_ops(registry, session));
    if (text == "alpha\nbeta\ngamma") {
        std::println("ops: {} operation(s) registered, round-trip ok ({} bytes)", registry.size(),
                     text.size());
    } else {
        std::println("ops: [FAIL] got unexpected text: {}", text);
        ++failures;
    }

    std::println();
    if (failures == 0) {
        std::println("selftest: OK");
        return 0;
    }
    std::println("selftest: {} failure(s)", failures);
    return 1;
}

} // namespace

int main(int argc, char** argv) {
    cli_options options;
    try {
        options = parse_cli(argc, argv);
    } catch (const std::invalid_argument& error) {
        std::println(stderr, "{}", error.what());
        return 2;
    }

    if (options.show_help) {
        print_usage();
        return 0;
    }
    if (options.show_version) {
        std::println("{} {}", kestrel::kProgramName, kestrel::kVersion);
        return 0;
    }

    auto engines = script::probe_engines();
    if (options.show_engines) {
        print_engines(engines);
        return 0;
    }

    platform::start_logging(platform::default_log_path());

    try {
        async::runtime runtime;

        auto settings = config::default_config();
        if (!options.config.empty()) {
            settings = runtime.await_sync(config::load(options.config));
        }
        LOG_INFO(quill::Frontend::get_logger("kestrel"), "workers={} theme={}",
                 runtime.worker_count(), settings.editor.theme);

        core::session session{runtime, options.file};
        ops::registry registry;
        ops::register_builtin_ops(registry);

        if (options.self_test) {
            const auto status = run_self_test(runtime, session, registry, engines);
            runtime.stop();
            platform::stop_logging();
            return status;
        }

        if (!options.file.empty()) {
            runtime.await_sync(session.open());
        }

        ui::app application{runtime, session, registry, std::move(engines)};
        application.run();

        runtime.stop();
    } catch (const std::exception& error) {
        std::println(stderr, "fatal: {}", error.what());
        platform::stop_logging();
        return 1;
    }

    platform::stop_logging();
    return 0;
}
