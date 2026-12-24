#pragma once

#include <cstddef>
#include <cstdint>

// Constants of the HackRF firmware's sweep mode (firmware/hackrf_usb/usb_api_sweep.c).
namespace specan::radio {

inline constexpr std::uint32_t SAMPLE_RATE_HZ = 20'000'000;
inline constexpr std::uint32_t BASEBAND_FILTER_HZ = 15'000'000;

// Its harmonics leak into the receiver.
inline constexpr double CLOCK_HZ = 20e6;

inline constexpr std::size_t BLOCK_BYTES = 16'384;
inline constexpr std::size_t BLOCK_SAMPLES = BLOCK_BYTES / 2;

// Each captured block is followed by this many discarded ones while the synthesizer settles.
inline constexpr std::uint32_t DISCARDED_BLOCKS = 2;

inline constexpr std::size_t SWEEP_RANGE_LIMIT = 10;
inline constexpr std::uint32_t MAX_FREQUENCY_MHZ = 7'250;

} // namespace specan::radio
