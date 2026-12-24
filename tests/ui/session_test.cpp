#include "ui/session.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <catch2/catch_test_macros.hpp>

#include "device/simulated_radio.hpp"
#include "support/temporary_directory.hpp"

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

TEST_CASE("a recording takes the place of the radio until it is closed", "[session]") {
    int argc = 0;
    QCoreApplication app(argc, nullptr);
    const test::TemporaryDirectory directory;
    const auto path = directory / "a.specan";

    Session session([] { return make_simulated_radio(); });
    const DisplayFrame* frame = nullptr;
    QObject::connect(&session, &Session::frame_arrived,
                     [&frame](const DisplayFrame* arrived) { frame = arrived; });
    SweepConfig config;
    config.ranges = {{5'000'000'000, 5'100'000'000}};
    session.configure(config);
    session.set_running(true);

    session.start_recording(path);
    REQUIRE(process_events_until(
        [&] { return session.recording_status()->length > std::chrono::milliseconds(300); }));
    session.stop_recording();
    CHECK_FALSE(session.recording_status().has_value());

    config.ranges = {{88'000'000, 108'000'000}};
    session.configure(config);
    const auto starts_at = [&frame](double hz) {
        return frame != nullptr && frame->layout->bands.front().start_hz == hz;
    };
    REQUIRE(process_events_until([&] { return starts_at(88e6); }));

    session.set_running(false);
    session.open_recording(path);
    CHECK(frame == nullptr);
    REQUIRE(process_events_until([&] { return starts_at(5e9); }));
    REQUIRE(process_events_until([&] { return !session.player()->state().is_playing; }));
    CHECK(frame->waterfall.row_count > 5);

    // The simulated radio has a harmonic of its clock at 5.04 GHz.
    const auto harmonic = [&frame] { return frame->traces[0][frame->traces[0].size() * 2 / 5]; };
    session.apply({.viewport = {.columns = 2000}});
    REQUIRE(process_events_until([&] { return frame->traces[0].size() == 2000; }));
    const float before = harmonic();
    session.apply({.viewport = {.columns = 2000}, .reject_spurs = true});
    CHECK(process_events_until([&] { return harmonic() < before - 10.0F; }));

    session.close_recording();
    CHECK(session.player() == nullptr);
    CHECK(process_events_until([&] { return starts_at(88e6); }));
}
