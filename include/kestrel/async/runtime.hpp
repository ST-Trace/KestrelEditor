#pragma once

#include <asio.hpp>

#include <cstddef>
#include <thread>
#include <utility>
#include <vector>

namespace kestrel::async {

/// Owns the single asio ::io_context that drives Kestrel.
///
/// Threading model:
///   * the FTXUI front-end runs on the main thread and never touches editor
///     state directly -- it only posts semantic input events here and receives
///     immutable view snapshots back;
///   * every mutation, coroutine and I/O operation runs on the worker pool,
///     serialised on one strand, so editor state needs no locks at all.
class runtime {
public:
    using executor_type = asio::io_context::executor_type;
    using strand_type = asio::strand<executor_type>;

    /// @param worker_count 0 selects a sensible default from the CPU count.
    explicit runtime(std::size_t worker_count = 0);
    ~runtime();

    runtime(const runtime&) = delete;
    runtime& operator=(const runtime&) = delete;

    [[nodiscard]] static auto default_worker_count() noexcept -> std::size_t;

    [[nodiscard]] auto context() noexcept -> asio::io_context& { return m_context; }
    [[nodiscard]] auto strand() noexcept -> strand_type& { return m_strand; }
    [[nodiscard]] auto worker_count() const noexcept -> std::size_t { return m_threads.size(); }

    /// Queue a callback on the engine strand.
    template <typename Fn>
    void post(Fn&& fn) {
        asio::post(m_strand, std::forward<Fn>(fn));
    }

    /// Fire-and-forget coroutine on the engine strand.
    template <typename T>
    void spawn(asio::awaitable<T>&& operation) {
        asio::co_spawn(m_strand, std::move(operation), asio::detached);
    }

    /// Run a coroutine on the strand and block until it finishes.
    ///
    /// Only safe to call from outside the pool (startup, or the UI thread):
    /// calling it from inside a worker thread deadlocks.
    template <typename T>
    auto await_sync(asio::awaitable<T>&& operation) -> T {
        return asio::co_spawn(m_strand, std::move(operation), asio::use_future).get();
    }

    void await_sync(asio::awaitable<void>&& operation);

    /// Stop accepting work and join the worker threads. Idempotent.
    void stop() noexcept;

private:
    asio::io_context m_context;
    strand_type m_strand;
    asio::executor_work_guard<executor_type> m_work_guard;
    std::vector<std::thread> m_threads;
};

} // namespace kestrel::async
