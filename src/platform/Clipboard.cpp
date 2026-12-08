#include "kestrel/platform/Clipboard.hpp"

#include <string>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace Kestrel::Platform {

#if defined(_WIN32)

namespace {

constexpr int kOpenAttempts = 10;
constexpr DWORD kOpenRetryDelayMs = 2;

/// The clipboard is a single global resource: another process may hold it for a
/// few milliseconds while it answers a WM_RENDERFORMAT, so retry briefly
/// instead of failing the key press.
[[nodiscard]] auto TryOpenClipboard() -> bool {
    for (int attempt = 0; attempt < kOpenAttempts; ++attempt) {
        if (OpenClipboard(nullptr) != FALSE) {
            return true;
        }
        Sleep(kOpenRetryDelayMs);
    }
    return false;
}

[[nodiscard]] auto Widen(std::string_view text) -> std::wstring {
    if (text.empty()) {
        return {};
    }
    const auto length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                            nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

[[nodiscard]] auto Narrow(std::wstring_view text) -> std::string {
    if (text.empty()) {
        return {};
    }
    const auto length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                            nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string narrow(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), narrow.data(),
                        length, nullptr, nullptr);
    return narrow;
}

} // namespace

auto ReadClipboardText() -> std::string {
    if (!TryOpenClipboard()) {
        return {};
    }

    std::string raw;
    if (const auto handle = GetClipboardData(CF_UNICODETEXT); handle != nullptr) {
        if (const auto* wide = static_cast<const wchar_t*>(GlobalLock(handle)); wide != nullptr) {
            raw = Narrow(wide);
            GlobalUnlock(handle);
        }
    }
    CloseClipboard();

    // Windows applications store CRLF; the buffer only knows LF.
    std::string normalized;
    normalized.reserve(raw.size());
    for (const char character : raw) {
        if (character != '\r') {
            normalized.push_back(character);
        }
    }
    return normalized;
}

auto WriteClipboardText(std::string_view text) -> bool {
    std::string platformText;
    platformText.reserve(text.size() + 8);
    for (const char character : text) {
        if (character == '\n') {
            platformText.push_back('\r');
        }
        platformText.push_back(character);
    }

    const auto wide = Widen(platformText);
    const auto bytes = (wide.size() + 1) * sizeof(wchar_t);

    if (!TryOpenClipboard()) {
        return false;
    }
    if (EmptyClipboard() == FALSE) {
        CloseClipboard();
        return false;
    }

    bool stored = false;
    if (const auto block = GlobalAlloc(GMEM_MOVEABLE, bytes); block != nullptr) {
        if (auto* target = static_cast<wchar_t*>(GlobalLock(block)); target != nullptr) {
            for (std::size_t index = 0; index < wide.size(); ++index) {
                target[index] = wide[index];
            }
            target[wide.size()] = L'\0';
            GlobalUnlock(block);

            // SetClipboardData takes ownership on success only.
            if (SetClipboardData(CF_UNICODETEXT, block) != nullptr) {
                stored = true;
            } else {
                GlobalFree(block);
            }
        } else {
            GlobalFree(block);
        }
    }

    CloseClipboard();
    return stored;
}

#else

auto ReadClipboardText() -> std::string {
    // No clipboard backend yet: the internal register still works, Ctrl-C and
    // Ctrl-V simply fall back to it.
    return {};
}

auto WriteClipboardText(std::string_view /*text*/) -> bool {
    return false;
}

#endif

} // namespace Kestrel::Platform
