#pragma once

#include <string_view>

#ifndef CLAVIX_VERSION
#define CLAVIX_VERSION "0.0.0"
#endif

namespace Clavix {

inline constexpr std::string_view kVersion = CLAVIX_VERSION;
inline constexpr std::string_view kProgramName = "Clavix";

} // namespace Clavix
