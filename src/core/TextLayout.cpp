#include "kestrel/core/TextLayout.hpp"

#include "kestrel/core/Utf8.hpp"

namespace Kestrel::Core {

auto ExpandLine(std::string_view line) -> ExpandedLine {
    ExpandedLine result;
    result.offsets.reserve(CodepointCount(line) + 1);
    result.offsets.push_back(0);

    std::size_t offset = 0;
    std::size_t column = 0;
    while (offset < line.size()) {
        const auto length = CodepointLength(line, offset);
        if (CodepointAt(line, offset) == U'\t') {
            const auto spaces = kTabWidth - (column % kTabWidth);
            result.text.append(spaces, ' ');
            column += spaces;
        } else {
            result.text.append(line.substr(offset, length));
            ++column;
        }
        offset += length;
        result.offsets.push_back(result.text.size());
    }

    return result;
}

} // namespace Kestrel::Core
