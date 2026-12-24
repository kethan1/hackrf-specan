#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "core/plan/radio_timing.hpp"
#include "specan/core/dsp/iq_sample.hpp"

namespace specan {

// One block of a firmware sweep: a header that overwrites the first samples, then samples.
struct SweepBlock {
    static constexpr std::size_t HEADER_BYTES = 10;

    using Bytes = std::span<const std::byte, radio::BLOCK_BYTES>;
    using MutableBytes = std::span<std::byte, radio::BLOCK_BYTES>;

    std::uint64_t frequency_hz;
    std::span<const IqSample> samples;

    [[nodiscard]] static std::optional<SweepBlock> parse(Bytes bytes);
    static void write_header(MutableBytes bytes, std::uint64_t frequency_hz);
};

[[nodiscard]] std::span<const IqSample> as_samples(std::span<const std::byte> bytes);

} // namespace specan
