#include "engine/engine.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <semaphore>
#include <thread>

#include "device/simulated_radio.hpp"

using namespace specan;
using namespace std::chrono_literals;

namespace {

constexpr std::uint64_t MHZ = 1'000'000;

template <typename Condition>
bool eventually(Condition condition, std::chrono::milliseconds timeout = 5s) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::sleep_for(2ms);
    }
    return true;
}

SweepConfig config_for(std::uint64_t start_mhz, std::uint64_t stop_mhz) {
    SweepConfig config;
    config.ranges = {{start_mhz * MHZ, stop_mhz * MHZ}};
    return config;
}

// Counts what it receives and checks that it fits the plan it was told about.
class CheckingConsumer : public SpectrumConsumer {
  public:
    void begin(std::shared_ptr<const SpectrumLayout> layout) override {
        bin_count = layout->bin_count;
    }
    void update(std::uint32_t first_bin, std::span<const float> power) override {
        if (first_bin + power.size() > bin_count) {
            out_of_range = true;
        }
    }
    void end_sweep(TimePoint /*time*/) override {
        ++sweeps;
    }
    void flush(TimePoint /*time*/) override {
        ++flushes;
    }

    std::atomic<std::uint32_t> bin_count = 0;
    std::atomic<int> sweeps = 0;
    std::atomic<int> flushes = 0;
    std::atomic<bool> out_of_range = false;
};

struct RadioLog {
    std::atomic<int> opened = 0;
    std::atomic<int> started = 0;
    std::atomic<int> stopped = 0;
    std::atomic<int> resets = 0;
    std::atomic<int> gains_set = 0;
    std::atomic<bool> present = true;
    std::atomic<bool> silent = false;
};

// Sends empty transfers, unless it is told to fall silent.
class ScriptedRadio : public Radio {
  public:
    explicit ScriptedRadio(RadioLog& log) : log_(log) {
        ++log_.opened;
    }

    [[nodiscard]] RadioInfo info() const override {
        return {.model = "Scripted", .firmware = "1", .serial = "2"};
    }
    void set_gain(const GainSettings& /*gain*/) override {
        ++log_.gains_set;
    }
    void start(const SweepPlan& /*plan*/, TransferSink& sink) override {
        ++log_.started;
        thread_ = std::jthread([this, &sink](const std::stop_token& stop) {
            const std::vector<std::byte> transfer(MAX_TRANSFER_BYTES);
            while (!stop.stop_requested()) {
                if (!log_.silent) {
                    sink.on_transfer(transfer);
                }
                std::this_thread::sleep_for(5ms);
            }
        });
    }
    void stop() override {
        ++log_.stopped;
        thread_ = {};
    }
    [[nodiscard]] bool is_streaming() const override {
        return log_.present;
    }
    void reset() override {
        ++log_.resets;
    }

  private:
    RadioLog& log_;
    std::jthread thread_;
};

RadioFactory scripted(RadioLog& log) {
    return [&log]() -> std::unique_ptr<Radio> {
        if (!log.present) {
            throw RadioError(RadioError::Kind::not_found, "No HackRF is connected.");
        }
        return std::make_unique<ScriptedRadio>(log);
    };
}

} // namespace

TEST_CASE("a sweep runs, changes its plan and stops", "[engine]") {
    CheckingConsumer consumer;
    Engine engine([] { return make_simulated_radio(); }, consumer);

    engine.configure(config_for(2400, 2500));
    CHECK(engine.status().state == EngineState::stopped);
    engine.start();
    REQUIRE(eventually([&] { return consumer.sweeps > 5; }));
    REQUIRE(eventually([&] { return engine.status().state == EngineState::running; }));
    CHECK(engine.status().radio->model == "Simulated HackRF");

    engine.configure(config_for(100, 110));
    const std::uint32_t bins = engine.plan()->bin_count;
    REQUIRE(eventually([&] { return consumer.bin_count == bins; }));
    const int sweeps = consumer.sweeps;
    REQUIRE(eventually([&] { return consumer.sweeps > sweeps + 5; }));

    engine.stop();
    REQUIRE(eventually([&] { return engine.status().state == EngineState::stopped; }));

    CHECK_FALSE(consumer.out_of_range);
    CHECK(engine.stats().invalid_blocks == 0);
    CHECK(engine.stats().missed_tunings == 0);
    CHECK(engine.stats().dropped_transfers == 0);
}

TEST_CASE("a refused configuration leaves the old one in place", "[engine]") {
    CheckingConsumer consumer;
    Engine engine([] { return make_simulated_radio(); }, consumer);
    engine.configure(config_for(2400, 2500));
    const auto plan = engine.plan();

    CHECK_THROWS_AS(engine.configure(config_for(200, 100)), PlanError);
    CHECK(engine.plan() == plan);
}

TEST_CASE("overtaken configurations never reach the radio", "[engine]") {
    RadioLog log;
    CheckingConsumer consumer;
    Engine engine(scripted(log), consumer);
    engine.start();
    for (std::uint64_t n = 0; n < 200; ++n) {
        engine.configure(config_for(100 + n, 200 + n));
    }
    const std::uint32_t bins = engine.plan()->bin_count;
    REQUIRE(eventually([&] { return engine.status().state == EngineState::running; }));
    REQUIRE(eventually([&] { return consumer.bin_count == bins; }));
    CHECK(log.started < 100);
}

TEST_CASE("gain changes do not interrupt the stream", "[engine]") {
    RadioLog log;
    CheckingConsumer consumer;
    Engine engine(scripted(log), consumer);
    engine.configure(config_for(100, 200));
    engine.start();
    REQUIRE(eventually([&] { return engine.status().state == EngineState::running; }));

    engine.set_gain({.lna_db = 40});
    REQUIRE(eventually([&] { return log.gains_set == 2; }));
    CHECK(log.started == 1);
}

TEST_CASE("the radio is found again after it was unplugged", "[engine]") {
    RadioLog log;
    log.present = false;
    CheckingConsumer consumer;
    Engine engine(scripted(log), consumer);
    engine.configure(config_for(100, 200));
    engine.start();
    REQUIRE(eventually([&] { return engine.status().state == EngineState::searching; }));
    CHECK(engine.status().message == "No HackRF is connected.");
    CHECK_FALSE(engine.status().radio.has_value());

    log.present = true;
    REQUIRE(eventually([&] { return engine.status().state == EngineState::running; }));
    CHECK(engine.status().message.empty());
}

TEST_CASE("a silent radio is restarted, then reset", "[engine]") {
    RadioLog log;
    CheckingConsumer consumer;
    Engine engine(scripted(log), consumer);
    engine.configure(config_for(100, 200));
    engine.start();
    REQUIRE(eventually([&] { return engine.status().state == EngineState::running; }));

    log.silent = true;
    REQUIRE(eventually([&] { return log.started == 2; }));
    CHECK(log.resets == 0);
    REQUIRE(eventually([&] { return log.resets == 1; }));

    log.silent = false;
    REQUIRE(eventually([&] { return engine.status().state == EngineState::running; }));
    CHECK(log.opened == 2);
}

TEST_CASE("a slow consumer costs data, not memory", "[engine]") {
    class BlockingConsumer : public CheckingConsumer {
      public:
        void update(std::uint32_t /*first_bin*/, std::span<const float> /*power*/) override {
            if (!released) {
                gate.acquire();
            }
        }
        std::binary_semaphore gate{0};
        std::atomic<bool> released = false;
    } consumer;

    ProcessingThread processing(consumer);
    processing.set_plan(std::make_shared<const SweepPlan>(make_sweep_plan(config_for(100, 110))));

    const std::vector<std::byte> transfer(Radio::MAX_TRANSFER_BYTES);
    for (int n = 0; n < 100; ++n) {
        processing.on_transfer(transfer);
    }
    CHECK(processing.stats().transfers == 100);
    CHECK(processing.stats().dropped_transfers >= 100 - 64 - 1);

    consumer.released = true;
    consumer.gate.release();
}

TEST_CASE("a refresh reaches the consumer without new data", "[engine]") {
    CheckingConsumer consumer;
    Engine engine([] { return make_simulated_radio(); }, consumer);
    const int flushes = consumer.flushes;
    engine.refresh();
    CHECK(eventually([&] { return consumer.flushes > flushes; }));
}
