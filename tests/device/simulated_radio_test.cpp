#include "device/simulated_radio.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <chrono>
#include <condition_variable>
#include <mutex>

#include "core/acquisition/spectrum_assembler.hpp"
#include "specan/testing/signals.hpp"
#include "specan/testing/spectrum_recorder.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;

namespace {

constexpr std::uint64_t MHZ = 1'000'000;

class TransferCollector : public TransferSink {
  public:
    void on_transfer(std::span<const std::byte> transfer) noexcept override {
        const std::lock_guard lock(mutex_);
        bytes_.insert(bytes_.end(), transfer.begin(), transfer.end());
        arrived_.notify_one();
    }

    std::vector<std::byte> wait_for(std::size_t size) {
        std::unique_lock lock(mutex_);
        arrived_.wait_for(lock, std::chrono::seconds(5), [&] { return bytes_.size() >= size; });
        return bytes_;
    }

  private:
    std::mutex mutex_;
    std::condition_variable arrived_;
    std::vector<std::byte> bytes_;
};

// Receives a carrier of -40 dBm at 2.405 GHz.
test::SpectrumRecorder receive(const SweepConfig& config, int vga_db) {
    const auto plan = std::make_shared<const SweepPlan>(make_sweep_plan(config));

    const auto radio = make_simulated_radio({{2'405'000'000.0, 0.0, -40.0}});
    radio->set_gain({.lna_db = 16, .vga_db = vga_db});

    TransferCollector collector;
    radio->start(*plan, collector);
    const auto bytes = collector.wait_for(Radio::MAX_TRANSFER_BYTES);
    radio->stop();

    test::SpectrumRecorder recorder;
    SpectrumAssembler(plan, recorder).consume(bytes, {});
    return recorder;
}

} // namespace

TEST_CASE("the simulated radio delivers calibrated carriers", "[device]") {
    SweepConfig config;
    config.ranges = {{2400 * MHZ, 2412 * MHZ}};

    SECTION("while it sweeps") {
        config.prefer_realtime = false;
    }
    SECTION("in real time") {
        config.prefer_realtime = true;
    }

    const auto quiet = receive(config, 0);
    const auto loud = receive(config, 10);
    const SweepPlan plan = make_sweep_plan(config);
    CHECK_THAT(plan.frequency_at(static_cast<double>(quiet.strongest_bin())),
               WithinAbs(2'405e6, plan.bin_width_hz));
    CHECK_THAT(test::decibels(quiet.power[quiet.strongest_bin()]), WithinAbs(-24.0, 1.5));
    CHECK_THAT(test::decibels(loud.power[loud.strongest_bin()]), WithinAbs(-14.0, 1.5));
}

TEST_CASE("spurs are removed while real carriers stay", "[device]") {
    SweepConfig config;
    config.ranges = {{2400 * MHZ, 2480 * MHZ}};
    config.reject_spurs = GENERATE(false, true);
    const auto plan = std::make_shared<const SweepPlan>(make_sweep_plan(config));

    const auto radio = make_simulated_radio({{2'433'000'000.0, 0.0, -80.0}});
    radio->set_gain({.lna_db = 32, .vga_db = 20});
    TransferCollector collector;
    radio->start(*plan, collector);
    const auto bytes = collector.wait_for(6 * Radio::MAX_TRANSFER_BYTES);
    radio->stop();

    test::FilteredRecorder recorder(*plan);
    SpectrumAssembler(plan, recorder).consume(bytes, {});

    std::vector<double> carriers;
    for (std::uint32_t bin = 1; bin + 1 < plan->bin_count; ++bin) {
        const float level = recorder.power[bin];
        if (test::decibels(level) > -45.0 && level > recorder.power[bin - 1] &&
            level >= recorder.power[bin + 1]) {
            carriers.push_back(plan->frequency_at(bin));
        }
    }
    if (config.reject_spurs) {
        REQUIRE(carriers.size() == 1);
        CHECK_THAT(carriers.front(), WithinAbs(2'433e6, plan->bin_width_hz));
    } else {
        CHECK(carriers.size() > 5);
    }
}

TEST_CASE("gain settings snap to what the hardware offers", "[device]") {
    const GainSettings wanted{.lna_db = 39, .vga_db = 63};

    CHECK(wanted.supported() == GainSettings{.lna_db = 32, .vga_db = 62});
    CHECK(GainSettings{.lna_db = 40, .vga_db = 20, .amp = true}.total_db() == 74);
    CHECK(GainSettings{.lna_db = -8, .vga_db = -1}.supported().total_db() == 0);
}
