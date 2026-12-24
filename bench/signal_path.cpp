// Measures how much of a CPU core each part of the signal path needs to keep up with a HackRF.

#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <vector>

#include "core/plan/sweep_plan.hpp"
#include "specan/core/dsp/welch.hpp"
#include "specan/display/display_pipeline.hpp"

using namespace specan;

namespace {

constexpr std::size_t BLOCK_SAMPLES = 8187;
constexpr double SWEEP_BLOCKS_PER_SECOND = 20e6 / (3 * 8192);
constexpr double STREAM_BLOCKS_PER_SECOND = 20e6 / 8192;

std::vector<IqSample> random_samples(std::size_t count) {
    std::mt19937 engine(1);
    std::uniform_int_distribution<int> value(-100, 100);

    std::vector<IqSample> samples(count);
    for (IqSample& sample : samples) {
        sample = {static_cast<std::int8_t>(value(engine)), static_cast<std::int8_t>(value(engine))};
    }
    return samples;
}

using Clock = std::chrono::steady_clock;

double seconds_per_call(const std::function<void()>& call) {
    constexpr std::chrono::milliseconds BUDGET{300};

    const auto start = Clock::now();
    std::size_t calls = 0;
    do {
        call();
        ++calls;
    } while (Clock::now() - start < BUDGET);
    return std::chrono::duration<double>(Clock::now() - start).count() / static_cast<double>(calls);
}

void benchmark_welch() {
    const std::vector<IqSample> samples = random_samples(BLOCK_SAMPLES);

    std::printf("Signal processing\n%-10s %12s %10s %10s\n", "FFT size", "us/block", "sweep",
                "stream");
    for (const std::size_t fft_size : {40, 200, 400, 404, 800, 2000, 4000, 8000}) {
        WelchEstimator welch(fft_size, WindowType::hann, Detector::average);
        const double seconds = seconds_per_call([&] {
            welch.reset();
            welch.accumulate(samples);
        });
        std::printf("%-10zu %12.1f %9.1f%% %9.1f%%\n", fft_size, seconds * 1e6,
                    seconds * SWEEP_BLOCKS_PER_SECOND * 100,
                    seconds * STREAM_BLOCKS_PER_SECOND * 100);
    }
}

// Sweeps of 6 GHz with every trace switched on.
void benchmark_display() {
    std::printf("\nDisplay\n%-10s %12s %10s %12s\n", "bins", "ms/sweep", "sweep", "ms/redraw");
    for (const double bin_width_hz : {50e3, 2.5e3}) {
        SweepConfig config;
        config.ranges = {{0, 6'000'000'000}};
        config.bin_width_hz = bin_width_hz;
        const auto plan = std::make_shared<const SweepPlan>(make_sweep_plan(config));

        DisplayPipeline pipeline;
        DisplaySettings settings{.viewport = {.columns = 1920}, .traces = {true, true, true, true}};
        pipeline.apply(settings);
        pipeline.flush({});
        pipeline.begin(plan);

        const std::vector<float> power(plan->fft_size / 4, 1e-7F);
        const double sweep = seconds_per_call([&] {
            for (const Tuning& tuning : plan->tunings) {
                for (const BinSlice& slice : tuning.slices) {
                    pipeline.update(slice.first_bin, power);
                }
            }
            pipeline.end_sweep(Clock::now());
        });
        const double redraw = seconds_per_call([&] {
            settings.viewport.right = settings.viewport.right == 1.0 ? 0.999 : 1.0;
            pipeline.apply(settings);
            pipeline.flush({});
        });
        std::printf("%-10u %12.2f %9.1f%% %12.2f\n", plan->bin_count, sweep * 1e3,
                    sweep / plan->sweep_seconds() * 100, redraw * 1e3);
    }
}

} // namespace

int main() {
    benchmark_welch();
    benchmark_display();
}
