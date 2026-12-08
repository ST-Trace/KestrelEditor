#pragma once

#include <string_view>

#ifndef KESTREL_VERSION
#define KESTREL_VERSION "0.0.0"
#endif

namespace Kestrel {

inline constexpr std::string_view kVersion = KESTREL_VERSION;
inline constexpr std::string_view kProgramName = "KestrelEditor";

} // namespace Kestrel
