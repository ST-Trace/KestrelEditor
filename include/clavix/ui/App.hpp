#pragma once

#include <memory>
#include <vector>

namespace Clavix::Async {
class Runtime;
}

namespace Clavix::Core {
class Session;
}

namespace Clavix::Ops {
class OpRegistry;
}

namespace Clavix::Script {
struct EngineInfo;
}

namespace Clavix::Ui {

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

} // namespace Clavix::Ui
