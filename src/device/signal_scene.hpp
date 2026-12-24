#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "specan/core/dsp/fft.hpp"
#include "specan/core/dsp/iq_sample.hpp"

namespace specan {

struct Emitter {
    double center_hz;
    // Zero for a carrier.
    double bandwidth_hz;
    // At the antenna input, over the whole bandwidth.
    double level_dbm;
    // The share of the time that it transmits.
    double duty = 1.0;
};

[[nodiscard]] std::vector<Emitter> make_demo_emitters();

// Synthesizes what a HackRF would receive from a set of transmitters.
class SignalScene {
  public:
    explicit SignalScene(std::vector<Emitter> emitters, std::uint64_t seed = 1);

    static constexpr std::size_t BLOCK_SAMPLES = 8'192;

    // One block of samples, `time_seconds` into the scene.
    void render(double lo_hz, double gain_db, double time_seconds,
                std::span<IqSample, BLOCK_SAMPLES> out);

  private:
    void add(const Emitter& emitter, double lo_hz, double gain_db);
    [[nodiscard]] bool is_transmitting(std::size_t emitter, double time_seconds) const;
    [[nodiscard]] std::complex<float> next_noise() noexcept;

    std::vector<Emitter> emitters_;
    std::uint64_t seed_;
    std::vector<std::complex<float>> noise_;
    std::size_t noise_position_ = 0;
    std::uint64_t random_state_;
    Fft synthesis_;
};

} // namespace specan
