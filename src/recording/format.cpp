#include "recording/format.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace specan::recording {
namespace {

// Generous limits that keep a damaged file from claiming all memory.
constexpr std::uint32_t MAX_BINS = 1U << 24;
constexpr std::uint32_t MAX_BANDS = 1U << 10;
constexpr double MAX_FREQUENCY_HZ = 1e12;
constexpr double MIN_BIN_WIDTH_HZ = 1e-3;

template <typename Integer> void put(Bytes& bytes, Integer value) {
    auto bits = static_cast<std::make_unsigned_t<Integer>>(value);
    for (std::size_t n = 0; n < sizeof(Integer); ++n) {
        bytes.push_back(static_cast<std::byte>(bits & 0xFF));
        bits >>= 8;
    }
}

template <typename Integer> Integer get(std::span<const std::byte> bytes) {
    std::make_unsigned_t<Integer> bits = 0;
    for (std::size_t n = bytes.size(); n > 0; --n) {
        bits = bits << 8 | std::to_integer<std::make_unsigned_t<Integer>>(bytes[n - 1]);
    }
    return static_cast<Integer>(bits);
}

bool is_frequency(double hz) {
    return std::isfinite(hz) && std::abs(hz) <= MAX_FREQUENCY_HZ;
}

} // namespace

void ByteWriter::u32(std::uint32_t value) {
    put(bytes_, value);
}

void ByteWriter::i64(std::int64_t value) {
    put(bytes_, value);
}

void ByteWriter::f64(double value) {
    put(bytes_, std::bit_cast<std::uint64_t>(value));
}

std::span<std::byte> ByteWriter::reserve(std::size_t count) {
    bytes_.resize(bytes_.size() + count);
    return std::span(bytes_).last(count);
}

std::uint32_t ByteReader::u32() {
    return get<std::uint32_t>(take(sizeof(std::uint32_t)));
}

std::int64_t ByteReader::i64() {
    return get<std::int64_t>(take(sizeof(std::int64_t)));
}

double ByteReader::f64() {
    return std::bit_cast<double>(get<std::uint64_t>(take(sizeof(std::uint64_t))));
}

std::span<const std::byte> ByteReader::take(std::size_t count) {
    if (bytes_.size() < count) {
        throw RecordingError("The recording is damaged.");
    }
    const auto taken = bytes_.first(count);
    bytes_ = bytes_.subspan(count);
    return taken;
}

void write_header(ByteWriter& out, const Header& header) {
    std::ranges::transform(MAGIC, out.reserve(MAGIC.size()).begin(),
                           [](char character) { return static_cast<std::byte>(character); });
    out.u32(VERSION);
    out.u32(0);
    out.i64(
        std::chrono::duration_cast<std::chrono::milliseconds>(header.started_at.time_since_epoch())
            .count());
}

void write_chunk_header(ByteWriter& out, const ChunkHeader& header) {
    out.u32(static_cast<std::uint32_t>(header.kind));
    out.u32(header.payload_bytes);
    out.i64(header.time.count());
}

void write_layout(ByteWriter& out, const SpectrumLayout& layout) {
    out.f64(layout.bin_width_hz);
    out.u32(layout.bin_count);
    out.u32(layout.carrier_half_width);
    out.u32(static_cast<std::uint32_t>(layout.bands.size()));
    for (const Band& band : layout.bands) {
        out.f64(band.start_hz);
        out.u32(band.first_bin);
        out.u32(band.bin_count);
    }
}

Header read_header(ByteReader& in) {
    const auto magic = in.take(MAGIC.size());
    if (!std::ranges::equal(magic, MAGIC, {}, {},
                            [](char character) { return static_cast<std::byte>(character); })) {
        throw RecordingError("This is not a recording.");
    }
    if (in.u32() != VERSION) {
        throw RecordingError("The recording was made by a newer version.");
    }
    static_cast<void>(in.u32());
    return {.started_at =
                std::chrono::system_clock::time_point(std::chrono::milliseconds(in.i64()))};
}

ChunkHeader read_chunk_header(ByteReader& in) {
    ChunkHeader header{};
    header.kind = static_cast<ChunkKind>(in.u32());
    header.payload_bytes = in.u32();
    header.time = std::chrono::microseconds(in.i64());
    return header;
}

SpectrumLayout read_layout(ByteReader& in) {
    SpectrumLayout layout;
    layout.bin_width_hz = in.f64();
    layout.bin_count = in.u32();
    layout.carrier_half_width = in.u32();
    const std::uint32_t band_count = in.u32();

    bool is_valid = is_frequency(layout.bin_width_hz) && layout.bin_width_hz >= MIN_BIN_WIDTH_HZ &&
                    layout.bin_count > 0 && layout.bin_count <= MAX_BINS &&
                    layout.carrier_half_width > 0 && layout.carrier_half_width <= MAX_BANDS &&
                    band_count > 0 && band_count <= MAX_BANDS;
    std::uint32_t next_bin = 0;
    for (std::uint32_t n = 0; is_valid && n < band_count; ++n) {
        const Band band{.start_hz = in.f64(), .first_bin = in.u32(), .bin_count = in.u32()};
        is_valid = is_frequency(band.start_hz) && band.first_bin == next_bin &&
                   band.bin_count > 0 && band.bin_count <= layout.bin_count - next_bin;
        next_bin += band.bin_count;
        layout.bands.push_back(band);
    }
    if (!is_valid || next_bin != layout.bin_count) {
        throw RecordingError("The recording is damaged.");
    }
    return layout;
}

} // namespace specan::recording
