#pragma once

#include <string>

namespace Kestrel::Core {

/// Text taken by a yank or a delete, plus the shape it was taken in.
///
/// The shape matters on the way back out: `p` on a line-wise register opens new
/// lines, on a character-wise register it splices text into the current line.
struct Register {
    std::string text;
    bool linewise{false};

    [[nodiscard]] auto Empty() const noexcept -> bool { return text.empty(); }

    void Clear() {
        text.clear();
        linewise = false;
    }
};

} // namespace Kestrel::Core
