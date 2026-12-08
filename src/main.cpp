#include <cstdio>
#include <print>
#include <string_view>

#include "kestrel/version.hpp"

// Tripwire: the build must run in C++26 mode (/std:c++latest on MSVC).
#ifdef _MSVC_LANG
static_assert(_MSVC_LANG > 202302L, "MSVC must compile with /std:c++latest (C++26 mode)");
#else
static_assert(__cplusplus > 202302L, "KestrelEditor requires C++26");
#endif

namespace {

constexpr std::string_view kUsage =
    "usage: KestrelEditor [options] [file ...]\n"
    "\n"
    "options:\n"
    "  -h, --help       show this help and exit\n"
    "  -v, --version    show version information and exit\n";

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg{argv[i]};
        if (arg == "-h" || arg == "--help") {
            std::print("{}", kUsage);
            return 0;
        }
        if (arg == "-v" || arg == "--version") {
            std::println("{} {}", kestrel::kProgramName, kestrel::kVersion);
            std::println("__cplusplus = {}", static_cast<long>(__cplusplus));
#ifdef _MSVC_LANG
            std::println("_MSVC_LANG = {}", static_cast<long>(_MSVC_LANG));
#endif
            return 0;
        }
    }

    std::println("{} {} - terminal editor (skeleton)", kestrel::kProgramName, kestrel::kVersion);
    std::println("files requested: {}", argc - 1);
    return 0;
}
