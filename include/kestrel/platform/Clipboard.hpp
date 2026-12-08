#pragma once

#include <string>
#include <string_view>

namespace Kestrel::Platform {

/// Read the system clipboard as UTF-8 with `\n` line endings.
/// Returns an empty string when the clipboard holds no text or cannot be
/// opened (another application may hold it for a moment).
[[nodiscard]] auto ReadClipboardText() -> std::string;

/// Put UTF-8 text on the system clipboard, converting line endings for
/// platforms that expect them. Returns false when the clipboard is busy.
[[nodiscard]] auto WriteClipboardText(std::string_view text) -> bool;

} // namespace Kestrel::Platform
