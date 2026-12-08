#include "kestrel/platform/Log.hpp"

#include <quill/Backend.h>
#include <quill/Frontend.h>
#include <quill/LogMacros.h>
#include <quill/sinks/FileSink.h>

#include <system_error>
#include <utility>

namespace Kestrel::Platform {

auto DefaultLogPath() -> std::filesystem::path {
    std::error_code error;
    auto directory = std::filesystem::temp_directory_path(error);
    if (error) {
        directory = std::filesystem::current_path();
    }
    return directory / "kestrel" / "kestrel.log";
}

void StartLogging(const std::filesystem::path& logFile) {
    std::error_code error;
    if (logFile.has_parent_path()) {
        std::filesystem::create_directories(logFile.parent_path(), error);
    }

    quill::Backend::start();

    auto sink = quill::Frontend::create_or_get_sink<quill::FileSink>(logFile, [] {
        quill::FileSinkConfig config;
        config.set_open_mode('w');
        config.set_filename_append_option(quill::FilenameAppendOption::None);
        return config;
    }());

    auto* logger = quill::Frontend::create_or_get_logger("kestrel", std::move(sink));
    LOG_INFO(logger, "logging started at {}", logFile.string());
}

void StopLogging() {
    quill::Backend::stop();
}

} // namespace Kestrel::Platform
