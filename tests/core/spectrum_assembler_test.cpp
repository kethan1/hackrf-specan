#include "core/acquisition/spectrum_assembler.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cstring>

#include "core/acquisition/sweep_block.hpp"
#include "support/signals.hpp"

using namespace specan;
using Catch::Matchers::WithinAbs;

namespace {

constexpr std::uint64_t MHZ = 1'000'000;

class RecordingConsumer : public SpectrumConsumer {
  public:
    void begin(std::shared_ptr<const SweepPlan> /*plan*/) override {}

    void update(std::uint32_t first_bin, std::span<const float> values) override {
        power.resize(std::max(power.size(), first_bin + values.size()));
        std::ranges::copy(values, power.begin() + first_bin);
    }

    void end_sweep() override {
        ++sweeps;
    }

    std::vector<float> power;
    int sweeps = 0;
};

// What a radio tuned to `lo_hz` receives of a carrier.
std::vector<IqSample> carrier(std::size_t count, double lo_hz, double frequency_hz) {
    return test::tone(count, (frequency_hz - lo_hz) / radio::SAMPLE_RATE_HZ, 127.0);
}

std::vector<std::byte> sweep_block(const SweepPlan& plan, const Tuning& tuning, double carrier_hz) {
    const double lo_hz = static_cast<double>(tuning.frequency_hz) + plan.hops->lo_offset_hz;
    const bool in_passband = std::abs(carrier_hz - lo_hz) < radio::BASEBAND_FILTER_HZ / 2.0;
    const auto samples = in_passband ? carrier(radio::BLOCK_SAMPLES, lo_hz, carrier_hz)
                                     : test::noise(radio::BLOCK_SAMPLES, 1.0);

    std::vector<std::byte> block(radio::BLOCK_BYTES);
    std::memcpy(block.data(), samples.data(), block.size());
    SweepBlock::write_header(std::span(block).first<radio::BLOCK_BYTES>(), tuning.frequency_hz);
    return block;
}

std::shared_ptr<const SweepPlan> plan_for(FrequencyRange range, SweepStyle style,
                                          std::uint32_t dwell_blocks = 1) {
    SweepConfig config;
    config.ranges = {range};
    config.style = style;
    config.dwell_blocks = dwell_blocks;
    config.prefer_realtime = false;
    return std::make_shared<const SweepPlan>(make_sweep_plan(config));
}

std::size_t strongest_bin(const RecordingConsumer& consumer) {
    return static_cast<std::size_t>(std::ranges::max_element(consumer.power) -
                                    consumer.power.begin());
}

} // namespace

TEST_CASE("block headers survive a round trip", "[assembler]") {
    std::vector<std::byte> bytes(radio::BLOCK_BYTES);
    const std::span block = std::span(bytes).first<radio::BLOCK_BYTES>();

    CHECK_FALSE(SweepBlock::parse(block).has_value());

    SweepBlock::write_header(block, 5'875'000'000);
    REQUIRE(SweepBlock::parse(block).has_value());
    CHECK(SweepBlock::parse(block)->frequency_hz == 5'875'000'000);
    CHECK(SweepBlock::parse(block)->samples.size() == 8187);
}

TEST_CASE("a carrier shows up at its frequency", "[assembler]") {
    const auto style = GENERATE(SweepStyle::clean, SweepStyle::fast);
    const double carrier_hz = GENERATE(2'401'000'000.0, 2'407'500'000.0 + 1e6, 2'436'350'000.0);

    const auto plan = plan_for({2400 * MHZ, 2460 * MHZ}, style);
    RecordingConsumer consumer;
    SpectrumAssembler assembler(plan, consumer);
    for (const Tuning& tuning : plan->tunings) {
        assembler.consume(sweep_block(*plan, tuning, carrier_hz));
    }

    CHECK(consumer.sweeps == 1);
    REQUIRE(consumer.power.size() == plan->bin_count);
    CHECK_THAT(plan->frequency_at(static_cast<double>(strongest_bin(consumer))),
               WithinAbs(carrier_hz, plan->bin_width_hz / 2));
    CHECK_THAT(test::decibels(consumer.power[strongest_bin(consumer)]), WithinAbs(0.0, 0.1));
}

TEST_CASE("the DC spike is bridged", "[assembler]") {
    const auto plan = plan_for({2400 * MHZ, 2415 * MHZ}, SweepStyle::fast);
    RecordingConsumer consumer;
    SpectrumAssembler assembler(plan, consumer);
    assembler.consume(sweep_block(*plan, plan->tunings.front(), 2'407'500'000.0));

    CHECK(test::decibels(consumer.power[strongest_bin(consumer)]) < -60.0);
}

TEST_CASE("a dwell collects several blocks per tuning", "[assembler]") {
    const auto plan = plan_for({2400 * MHZ, 2420 * MHZ}, SweepStyle::clean, 3);
    RecordingConsumer consumer;
    SpectrumAssembler assembler(plan, consumer);

    const auto block = sweep_block(*plan, plan->tunings.front(), 2'401'000'000.0);
    assembler.consume(block);
    assembler.consume(block);
    CHECK(consumer.power.empty());
    assembler.consume(block);
    CHECK_FALSE(consumer.power.empty());
}

TEST_CASE("lost blocks are counted and do not shift the spectrum", "[assembler]") {
    const auto plan = plan_for({2400 * MHZ, 2460 * MHZ}, SweepStyle::clean);
    RecordingConsumer consumer;
    SpectrumAssembler assembler(plan, consumer);

    for (const std::size_t tuning : {0U, 1U, 4U, 5U, 0U, 1U, 2U, 1U}) {
        assembler.consume(sweep_block(*plan, plan->tunings[tuning], 2'448'000'000.0));
    }
    assembler.consume(std::vector<std::byte>(radio::BLOCK_BYTES));

    const AcquisitionStats stats = assembler.take_stats();
    CHECK(stats.missed_tunings == 2 + 4);
    CHECK(stats.invalid_blocks == 1);
    CHECK(consumer.sweeps == 2);
    CHECK_THAT(plan->frequency_at(static_cast<double>(strongest_bin(consumer))),
               WithinAbs(2'448'000'000.0, plan->bin_width_hz));
    CHECK(assembler.take_stats().missed_tunings == 0);
}

TEST_CASE("a stream is cut into updates however it arrives", "[assembler]") {
    SweepConfig config;
    config.ranges = {{100 * MHZ, 110 * MHZ}};
    config.bin_width_hz = GENERATE(50'000.0, 500.0);
    const auto plan = std::make_shared<const SweepPlan>(make_sweep_plan(config));
    REQUIRE(plan->is_realtime());

    const double carrier_hz = 103'000'000.0;
    const auto samples = carrier(400'000, static_cast<double>(plan->center_hz), carrier_hz);
    const auto bytes = std::as_bytes(std::span(samples));

    const auto run = [&](std::size_t chunk) {
        RecordingConsumer consumer;
        SpectrumAssembler assembler(plan, consumer);
        for (std::size_t offset = 0; offset < bytes.size(); offset += chunk) {
            assembler.consume(bytes.subspan(offset, std::min(chunk, bytes.size() - offset)));
        }
        return consumer;
    };

    const RecordingConsumer whole = run(bytes.size());
    const RecordingConsumer pieces = run(6'000);

    CHECK(whole.sweeps > 0);
    CHECK(whole.sweeps == pieces.sweeps);
    CHECK(whole.power == pieces.power);
    CHECK_THAT(plan->frequency_at(static_cast<double>(strongest_bin(whole))),
               WithinAbs(carrier_hz, plan->bin_width_hz));
}

TEST_CASE("the converter's peak level is reported", "[assembler]") {
    const auto plan = plan_for({2400 * MHZ, 2420 * MHZ}, SweepStyle::clean);
    RecordingConsumer consumer;
    SpectrumAssembler assembler(plan, consumer);
    assembler.consume(sweep_block(*plan, plan->tunings.front(), 2'401'000'000.0));

    CHECK(assembler.take_stats().peak_magnitude == 127);
}
