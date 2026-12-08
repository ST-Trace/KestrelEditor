#include "kestrel/ops/registry.hpp"

#include <algorithm>
#include <utility>

namespace kestrel::ops {

void registry::add(op_descriptor descriptor, handler fn) {
    m_descriptors.push_back(std::move(descriptor));
    m_handlers.push_back(std::move(fn));
}

auto registry::contains(std::string_view name) const -> bool {
    return std::ranges::any_of(m_descriptors, [name](const op_descriptor& descriptor) {
        return descriptor.name == name;
    });
}

auto registry::invoke(op_context& context, std::string_view name,
                      std::span<const std::string> args) -> asio::awaitable<op_result> {
    for (std::size_t index = 0; index < m_descriptors.size(); ++index) {
        if (m_descriptors[index].name == name) {
            co_return co_await m_handlers[index](context, args);
        }
    }

    co_return op_result{.ok = false, .value = {}, .error = "unknown operation: " + std::string{name}};
}

} // namespace kestrel::ops
