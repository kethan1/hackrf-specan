#include "core/acquisition/sweep_block.hpp"

namespace specan {
namespace {

constexpr std::byte MARKER{0x7F};
constexpr std::size_t MARKER_BYTES = 2;

} // namespace

std::optional<SweepBlock> SweepBlock::parse(Bytes bytes) {
    if (bytes[0] != MARKER || bytes[1] != MARKER) {
        return std::nullopt;
    }

    std::uint64_t frequency_hz = 0;
    for (std::size_t n = HEADER_BYTES; n > MARKER_BYTES; --n) {
        frequency_hz = frequency_hz << 8 | std::to_integer<std::uint64_t>(bytes[n - 1]);
    }
    return SweepBlock{frequency_hz, as_samples(bytes.subspan(HEADER_BYTES))};
}

void SweepBlock::write_header(MutableBytes bytes, std::uint64_t frequency_hz) {
    bytes[0] = MARKER;
    bytes[1] = MARKER;
    for (std::size_t n = MARKER_BYTES; n < HEADER_BYTES; ++n) {
        bytes[n] = static_cast<std::byte>(frequency_hz & 0xFF);
        frequency_hz >>= 8;
    }
}

std::span<const IqSample> as_samples(std::span<const std::byte> bytes) {
    return {reinterpret_cast<const IqSample*>(bytes.data()), bytes.size() / sizeof(IqSample)};
}

} // namespace specan
