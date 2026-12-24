#include "device/signal_scene.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

#include "core/plan/radio_timing.hpp"

namespace specan {
namespace {

constexpr std::size_t NOISE_TABLE_SIZE = 65'521;
constexpr double FULL_SCALE = 128.0;

// With no gain, a tone of this level drives the converter to full scale.
constexpr double FULL_SCALE_INPUT_DBM = 0.0;
constexpr double NOISE_DBM_PER_HZ = -165.0;
constexpr double CONVERTER_NOISE = 0.4;
constexpr double DC_OFFSET = 2.0;

constexpr double BURST_SECONDS = 0.02;

// Self-made carriers like those of a real HackRF: one that moves with the tuner and the harmonics
// of the clock. The level is at the antenna input.
constexpr double SPUR_OFFSET_HZ = 3.75e6;
constexpr double CLOCK_HZ = 20e6;
constexpr double SPUR_DBM = -80.0;

constexpr double BIN_HZ = double{radio::SAMPLE_RATE_HZ} / SignalScene::BLOCK_SAMPLES;

double amplitude(double level_dbm, double gain_db) {
    return FULL_SCALE * std::pow(10.0, (level_dbm + gain_db - FULL_SCALE_INPUT_DBM) / 20.0);
}

// A fifth-order Butterworth, close to the shape of the HackRF's baseband filter.
double filter_response(double offset_hz) {
    const double ratio = offset_hz / (radio::BASEBAND_FILTER_HZ / 2.0 * 1.1);
    return 1.0 / std::sqrt(1.0 + std::pow(ratio, 10.0));
}

std::uint64_t mix(std::uint64_t value) {
    value ^= value >> 33;
    value *= 0xFF51AFD7ED558CCDULL;
    value ^= value >> 33;
    value *= 0xC4CEB9FE1A85EC53ULL;
    return value ^ value >> 33;
}

std::int8_t quantize(float value) {
    return static_cast<std::int8_t>(std::clamp(std::lround(value), -128L, 127L));
}

} // namespace

std::vector<Emitter> make_demo_emitters() {
    std::vector<Emitter> emitters;

    for (const double mhz : {88.5, 91.1, 94.9, 98.7, 101.3, 104.5, 107.7}) {
        emitters.push_back({mhz * 1e6, 180e3, -62.0 - std::fmod(mhz * 7.0, 18.0)});
    }
    for (const double mhz : {433.92, 868.3, 915.0}) {
        emitters.push_back({mhz * 1e6, 40e3, -58.0, 0.2});
    }
    for (const double mhz : {739.0, 881.5, 1937.5, 2140.0, 2355.0, 2630.0}) {
        emitters.push_back({mhz * 1e6, 9e6, -68.0 - std::fmod(mhz, 9.0)});
    }
    for (const double mhz : {2412.0, 2437.0, 2462.0}) {
        emitters.push_back({mhz * 1e6, 16.6e6, -55.0 - std::fmod(mhz, 13.0), 0.45});
    }
    for (int channel = 0; channel < 40; ++channel) {
        emitters.push_back({(2402.0 + 2.0 * channel) * 1e6, 1e6, -60.0, 0.02});
    }
    for (const double mhz : {1575.42, 2250.0, 2695.0, 5805.0}) {
        emitters.push_back({mhz * 1e6, 0.0, -75.0});
    }
    return emitters;
}

SignalScene::SignalScene(std::vector<Emitter> emitters, std::uint64_t seed)
    : emitters_(std::move(emitters)), seed_(seed), noise_(NOISE_TABLE_SIZE),
      random_state_(mix(seed)), synthesis_(BLOCK_SAMPLES, FftDirection::inverse) {
    std::mt19937_64 engine(seed);
    std::normal_distribution<float> distribution(0.0F, std::sqrt(0.5F));
    for (std::complex<float>& value : noise_) {
        value = {distribution(engine), distribution(engine)};
    }
}

void SignalScene::render(double lo_hz, double gain_db, double time_seconds,
                         std::span<IqSample, BLOCK_SAMPLES> out) {
    random_state_ = mix(random_state_ + 1);
    noise_position_ = random_state_ % noise_.size();

    const double thermal = amplitude(NOISE_DBM_PER_HZ + 10.0 * std::log10(BIN_HZ), gain_db);
    const auto noise_floor =
        static_cast<float>(std::hypot(thermal, CONVERTER_NOISE / std::sqrt(double{BLOCK_SAMPLES})));
    for (std::complex<float>& bin : synthesis_.input()) {
        bin = noise_floor * next_noise();
    }
    synthesis_.input()[0] += static_cast<float>(DC_OFFSET);

    for (std::size_t n = 0; n < emitters_.size(); ++n) {
        if (is_transmitting(n, time_seconds)) {
            add(emitters_[n], lo_hz, gain_db);
        }
    }

    add({lo_hz + SPUR_OFFSET_HZ, 0.0, SPUR_DBM}, lo_hz, gain_db);
    add({std::round(lo_hz / CLOCK_HZ) * CLOCK_HZ, 0.0, SPUR_DBM}, lo_hz, gain_db);

    synthesis_.execute();
    std::ranges::transform(synthesis_.output(), out.begin(), [](std::complex<float> value) {
        return IqSample{quantize(value.real()), quantize(value.imag())};
    });
}

void SignalScene::add(const Emitter& emitter, double lo_hz, double gain_db) {
    constexpr long HALF = BLOCK_SAMPLES / 2;

    const double offset_hz = emitter.center_hz - lo_hz;
    const long first = std::lround((offset_hz - emitter.bandwidth_hz / 2) / BIN_HZ);
    const long last = std::lround((offset_hz + emitter.bandwidth_hz / 2) / BIN_HZ);
    const double per_bin =
        amplitude(emitter.level_dbm, gain_db) / std::sqrt(static_cast<double>(last - first + 1));

    for (long bin = std::max(first, -HALF); bin <= std::min(last, HALF - 1); ++bin) {
        const std::complex<float> shape = emitter.bandwidth_hz > 0 ? next_noise() : 1.0F;
        const double response = filter_response(static_cast<double>(bin) * BIN_HZ);
        synthesis_.input()[static_cast<std::size_t>(bin + BLOCK_SAMPLES) % BLOCK_SAMPLES] +=
            static_cast<float>(per_bin * response) * shape;
    }
}

bool SignalScene::is_transmitting(std::size_t emitter, double time_seconds) const {
    const auto slot = static_cast<std::uint64_t>(time_seconds / BURST_SECONDS);
    const auto draw = mix(seed_ + slot * 1'000'003 + emitter) >> 11;
    return static_cast<double>(draw) * 0x1p-53 < emitters_[emitter].duty;
}

std::complex<float> SignalScene::next_noise() noexcept {
    noise_position_ = noise_position_ + 1 < noise_.size() ? noise_position_ + 1 : 0;
    return noise_[noise_position_];
}

} // namespace specan
