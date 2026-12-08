#include "kestrel/platform/log.hpp"

#include <quill/Backend.h>
#include <quill/Frontend.h>
#include <quill/LogMacros.h>
#include <quill/sinks/FileSink.h>

#include <system_error>
#include <utility>

namespace kestrel::platform {

auto default_log_path() -> std::filesystem::path {
    std::error_code error;
    auto directory = std::filesystem::temp_directory_path(error);
    if (error) {
        directory = std::filesystem::current_path();
    }
    return directory / "kestrel" / "kestrel.log";
}

void start_logging(const std::filesystem::path& log_file) {
    std::error_code error;
    if (log_file.has_parent_path()) {
        std::filesystem::create_directories(log_file.parent_path(), error);
    }

    quill::Backend::start();

    auto sink = quill::Frontend::create_or_get_sink<quill::FileSink>(log_file, [] {
        quill::FileSinkConfig config;
        config.set_open_mode('w');
        config.set_filename_append_option(quill::FilenameAppendOption::None);
        return config;
    }());

    auto* logger = quill::Frontend::create_or_get_logger("kestrel", std::move(sink));
    LOG_INFO(logger, "logging started at {}", log_file.string());
}

void stop_logging() {
    quill::Backend::stop();
}

} // namespace kestrel::platform
