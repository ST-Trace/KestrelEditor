#include "kestrel/async/runtime.hpp"

namespace kestrel::async {

auto runtime::default_worker_count() noexcept -> std::size_t {
    const auto hardware = std::thread::hardware_concurrency();
    if (hardware <= 2U) {
        return 1U;
    }
    return static_cast<std::size_t>(hardware) - 1U;
}

runtime::runtime(std::size_t worker_count)
    : m_strand(asio::make_strand(m_context)),
      m_work_guard(asio::make_work_guard(m_context)) {
    if (worker_count == 0) {
        worker_count = default_worker_count();
    }

    m_threads.reserve(worker_count);
    for (std::size_t index = 0; index < worker_count; ++index) {
        m_threads.emplace_back([this] { m_context.run(); });
    }
}

runtime::~runtime() {
    stop();
}

void runtime::await_sync(asio::awaitable<void>&& operation) {
    asio::co_spawn(m_strand, std::move(operation), asio::use_future).get();
}

void runtime::stop() noexcept {
    m_work_guard.reset();
    m_context.stop();
    for (auto& thread : m_threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    m_threads.clear();
}

} // namespace kestrel::async
