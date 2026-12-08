#pragma once

#include <memory>
#include <vector>

namespace kestrel::async {
class runtime;
}

namespace kestrel::core {
class session;
}

namespace kestrel::ops {
class registry;
}

namespace kestrel::script {
struct engine_info;
}

namespace kestrel::ui {

/// FTXUI front-end.
///
/// This is the only layer allowed to include FTXUI. It owns the terminal and
/// the render loop on the main thread, and speaks to the rest of the editor in
/// exactly two directions:
///
///   * input:  FTXUI event -> core::input_event -> posted to the engine strand;
///   * output: engine strand -> core::view_state snapshot -> screen.Post().
///
/// It never touches editor state, never runs a coroutine and never blocks on
/// I/O, which keeps the drawing loop independent from the async engine.
class app {
public:
    app(async::runtime& runtime, core::session& session, ops::registry& registry,
        std::vector<script::engine_info> engines);
    ~app();

    app(const app&) = delete;
    app& operator=(const app&) = delete;

    /// Blocks until the user quits.
    void run();

private:
    struct impl;
    std::unique_ptr<impl> m_impl;
};

} // namespace kestrel::ui
