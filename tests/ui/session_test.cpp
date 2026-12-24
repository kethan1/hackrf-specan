#include "ui/session.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <catch2/catch_test_macros.hpp>

#include "device/simulated_radio.hpp"

using namespace specan;
using namespace specan::ui;

namespace {

template <typename Condition> bool process_events_until(Condition condition) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < 5000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return condition();
}

} // namespace

TEST_CASE("frames reach the GUI thread and follow the settings", "[session]") {
    int argc = 0;
    QCoreApplication app(argc, nullptr);

    Session session([] { return make_simulated_radio(); });
    const DisplayFrame* frame = nullptr;
    QObject::connect(&session, &Session::frame_arrived,
                     [&frame](const DisplayFrame* arrived) { frame = arrived; });

    SweepConfig config;
    config.ranges = {{2'400'000'000, 2'500'000'000}};
    session.configure(config);
    session.apply({.viewport = {.columns = 300}});
    session.set_running(true);

    REQUIRE(process_events_until([&] { return frame != nullptr && !frame->peaks.empty(); }));
    CHECK(frame->layout == session.engine().plan());
    CHECK(frame->traces[0].size() == 300);

    session.set_running(false);
    REQUIRE(process_events_until(
        [&] { return session.engine().status().state == EngineState::stopped; }));
    session.apply({.viewport = {.left = 0.4, .right = 0.6, .columns = 500}});
    CHECK(process_events_until([&] { return frame->traces[0].size() == 500; }));
}
