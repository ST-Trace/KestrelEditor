#include "kestrel/async/Runtime.hpp"

namespace Kestrel::Async {

auto Runtime::DefaultWorkerCount() noexcept -> std::size_t {
    const auto hardware = std::thread::hardware_concurrency();
    if (hardware <= 2U) {
        return 1U;
    }
    return static_cast<std::size_t>(hardware) - 1U;
}

Runtime::Runtime(std::size_t workerCount)
    : _strand(asio::make_strand(_context)),
      _workGuard(asio::make_work_guard(_context)) {
    if (workerCount == 0) {
        workerCount = DefaultWorkerCount();
    }

    _threads.reserve(workerCount);
    for (std::size_t index = 0; index < workerCount; ++index) {
        _threads.emplace_back([this] { _context.run(); });
    }
}

Runtime::~Runtime() {
    Stop();
}

void Runtime::AwaitSync(asio::awaitable<void>&& operation) {
    asio::co_spawn(_strand, std::move(operation), asio::use_future).get();
}

void Runtime::Stop() noexcept {
    _workGuard.reset();
    _context.stop();
    for (auto& thread : _threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    _threads.clear();
}

} // namespace Kestrel::Async
