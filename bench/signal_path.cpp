// Measures how much of a CPU core each part of the signal path needs to keep up with a HackRF.

#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

#include "core/dsp/welch.hpp"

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

double seconds_per_call(const std::function<void()>& call) {
    using Clock = std::chrono::steady_clock;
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

    std::printf("%-10s %12s %10s %10s\n", "FFT size", "us/block", "sweep", "stream");
    for (const std::size_t fft_size : {40, 200, 400, 404, 800, 1000, 2000, 4000, 8000}) {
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

} // namespace

int main() {
    benchmark_welch();
}
