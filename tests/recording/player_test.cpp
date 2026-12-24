#include "recording/player.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <thread>

#include "support/recordings.hpp"
#include "support/temporary_directory.hpp"

using namespace specan;
using namespace specan::recording;
using namespace std::chrono_literals;

namespace {

// Remembers how the last sweep it received was numbered by record_sweeps().
class SweepWatcher final : public SpectrumConsumer {
  public:
    void begin(std::shared_ptr<const SpectrumLayout> /*layout*/) override {
        ++begins;
        sweeps = 0;
    }
    void update(std::uint32_t /*first_bin*/, std::span<const float> power) override {
        number_ = static_cast<int>(std::lround(-10.0F * std::log10(power.front())));
    }
    void end_sweep(TimePoint time) override {
        if (sweeps > 0 && time < last_time_) {
            went_backwards = true;
        }
        last_time_ = time;
        ++sweeps;
    }
    void flush(TimePoint /*time*/) override {
        shown = number_;
        ++flushes;
    }

    std::atomic<int> begins = 0;
    std::atomic<int> sweeps = 0;
    std::atomic<int> shown = -1;
    std::atomic<int> flushes = 0;
    std::atomic<bool> went_backwards = false;

  private:
    int number_ = -1;
    TimePoint last_time_;
};

template <typename Condition> bool eventually(Condition condition) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::sleep_for(1ms);
    }
    return true;
}

} // namespace

TEST_CASE("a recording plays at its own pace and stops at the end", "[player]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "a.specan", 5);

    SweepWatcher watcher;
    const auto start = std::chrono::steady_clock::now();
    Player player(directory / "a.specan", watcher);
    REQUIRE(eventually([&] { return !player.state().is_playing; }));
    const auto elapsed = std::chrono::steady_clock::now() - start;

    CHECK(elapsed >= 395ms);
    CHECK(elapsed < 900ms);
    CHECK(watcher.sweeps == 5);
    CHECK(watcher.shown == 4);
    CHECK(player.state().position == player.length());
    CHECK_FALSE(watcher.went_backwards);
}

TEST_CASE("playing again starts over", "[player]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "a.specan", 3);

    SweepWatcher watcher;
    Player player(directory / "a.specan", watcher);
    REQUIRE(eventually([&] { return !player.state().is_playing; }));

    player.set_playing(true);
    REQUIRE(eventually([&] { return watcher.begins == 2; }));
    REQUIRE(eventually([&] { return !player.state().is_playing; }));
    CHECK(watcher.sweeps == 3);
}

TEST_CASE("the speed can be changed", "[player]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "a.specan", 50);

    SweepWatcher watcher;
    Player player(directory / "a.specan", watcher);
    const auto start = std::chrono::steady_clock::now();
    player.set_speed(50.0);
    REQUIRE(eventually([&] { return !player.state().is_playing; }));
    CHECK(std::chrono::steady_clock::now() - start < 1s);
    CHECK(watcher.sweeps == 50);
}

TEST_CASE("seeking shows what led up to the position", "[player]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "a.specan", 60);

    SweepWatcher watcher;
    Player player(directory / "a.specan", watcher);
    player.set_playing(false);

    player.seek(4s);
    REQUIRE(eventually([&] { return watcher.shown == 40; }));
    CHECK(watcher.sweeps == 41);
    CHECK(player.state().position == 4s);

    player.seek(1s);
    REQUIRE(eventually([&] { return watcher.shown == 10; }));
    CHECK(watcher.sweeps == 11);

    player.seek(1h);
    REQUIRE(eventually([&] { return watcher.shown == 59; }));
    CHECK_FALSE(player.state().is_playing);
    CHECK_FALSE(watcher.went_backwards);
}

TEST_CASE("a paused player still answers a refresh", "[player]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "a.specan", 60);

    SweepWatcher watcher;
    Player player(directory / "a.specan", watcher);
    player.set_playing(false);
    player.seek(2s);
    REQUIRE(eventually([&] { return watcher.shown == 20; }));

    const int flushes = watcher.flushes;
    player.refresh();
    CHECK(eventually([&] { return watcher.flushes > flushes; }));
    CHECK(watcher.shown == 20);
}

TEST_CASE("playback stops at damage that only shows up later", "[player]") {
    const test::TemporaryDirectory directory;
    const auto path = directory / "a.specan";
    {
        Recorder recorder(path);
        recorder.begin(test::small_layout());
        test::record_sweeps(recorder, 0, 2);
        recorder.update(15, std::vector<float>(20, 0.5F));
        recorder.flush(test::RECORDING_START + 200ms);
    }

    SweepWatcher watcher;
    Player player(path, watcher);
    REQUIRE(eventually([&] { return !player.state().error.empty(); }));
    CHECK_FALSE(player.state().is_playing);
    CHECK(watcher.sweeps == 2);
}
