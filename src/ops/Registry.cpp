#include "kestrel/ops/Registry.hpp"

#include <algorithm>
#include <utility>

namespace Kestrel::Ops {

void OpRegistry::Add(OpDescriptor descriptor, Handler handler) {
    _descriptors.push_back(std::move(descriptor));
    _handlers.push_back(std::move(handler));
}

auto OpRegistry::Contains(std::string_view name) const -> bool {
    return std::ranges::any_of(_descriptors, [name](const OpDescriptor& descriptor) {
        return descriptor.name == name;
    });
}

auto OpRegistry::Invoke(OpContext& context, std::string_view name,
                        std::span<const std::string> args) -> asio::awaitable<OpResult> {
    for (std::size_t index = 0; index < _descriptors.size(); ++index) {
        if (_descriptors[index].name == name) {
            co_return co_await _handlers[index](context, args);
        }
    }

    co_return OpResult{.ok = false,
                       .value = {},
                       .error = "unknown operation: " + std::string{name}};
}

} // namespace Kestrel::Ops
