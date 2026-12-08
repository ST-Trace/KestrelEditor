#pragma once

#include <memory>
#include <vector>

namespace Kestrel::Async {
class Runtime;
}

namespace Kestrel::Core {
class Session;
}

namespace Kestrel::Ops {
class OpRegistry;
}

namespace Kestrel::Script {
struct EngineInfo;
}

namespace Kestrel::Ui {

/// FTXUI front-end.
///
/// This is the only layer allowed to include FTXUI. It owns the terminal and
/// the render loop on the main thread, and speaks to the rest of the editor in
/// exactly two directions:
///
///   * input:  FTXUI event -> Core::InputEvent -> posted to the engine strand;
///   * output: engine strand -> Core::ViewState snapshot -> screen.Post().
///
/// It never touches editor state, never runs a coroutine and never blocks on
/// I/O, which keeps the drawing loop independent from the async engine.
class App {
public:
    App(Async::Runtime& runtime, Core::Session& session, Ops::OpRegistry& registry,
        std::vector<Script::EngineInfo> engines);
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    /// Blocks until the user quits.
    void Run();

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

} // namespace Kestrel::Ui
