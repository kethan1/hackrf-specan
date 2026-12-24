#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "core/plan/spectrum_layout.hpp"

// A recording starts with a header, followed by chunks. Numbers are little-endian.
//
//   Header    "SPECANRC", u32 version, u32 zero, i64 start time in ms since 1970
//   Chunk     u32 kind, u32 payload bytes, i64 time in us since the start, payload
//   Layout    f64 bin width in Hz, u32 bins, u32 carrier half width, u32 bands,
//             then for each band: f64 start in Hz, u32 first bin, u32 bins
//   Spectrum  any number of: u32 first bin, u32 bins, one level for each bin.
//             Zero bins mark the end of a sweep.
//
// A level of 255 is full scale, and every step below is half a decibel. Files that were cut off can
// be read up to the last complete chunk.
namespace specan::recording {

inline constexpr std::array<char, 8> MAGIC{'S', 'P', 'E', 'C', 'A', 'N', 'R', 'C'};
inline constexpr std::uint32_t VERSION = 1;
inline constexpr std::size_t HEADER_BYTES = 24;
inline constexpr std::size_t CHUNK_HEADER_BYTES = 16;

inline constexpr const char* FILE_EXTENSION = "specan";

enum class ChunkKind : std::uint32_t {
    layout = 1,
    spectrum = 2,
};

struct Header {
    std::chrono::system_clock::time_point started_at;
};

struct ChunkHeader {
    ChunkKind kind;
    std::uint32_t payload_bytes;
    std::chrono::microseconds time;
};

using Bytes = std::vector<std::byte>;

// Appends numbers to a buffer.
class ByteWriter {
  public:
    explicit ByteWriter(Bytes& bytes) : bytes_(bytes) {}

    void u32(std::uint32_t value);
    void i64(std::int64_t value);
    void f64(double value);
    // Makes room for `count` bytes, which are for the caller to fill.
    [[nodiscard]] std::span<std::byte> reserve(std::size_t count);

  private:
    Bytes& bytes_;
};

class RecordingError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

// Takes numbers from the front of a buffer. Throws RecordingError if it is too short.
class ByteReader {
  public:
    explicit ByteReader(std::span<const std::byte> bytes) : bytes_(bytes) {}

    [[nodiscard]] bool is_empty() const noexcept {
        return bytes_.empty();
    }
    [[nodiscard]] std::uint32_t u32();
    [[nodiscard]] std::int64_t i64();
    [[nodiscard]] double f64();
    [[nodiscard]] std::span<const std::byte> take(std::size_t count);

  private:
    std::span<const std::byte> bytes_;
};

void write_header(ByteWriter& out, const Header& header);
void write_chunk_header(ByteWriter& out, const ChunkHeader& header);
void write_layout(ByteWriter& out, const SpectrumLayout& layout);

[[nodiscard]] Header read_header(ByteReader& in);
[[nodiscard]] ChunkHeader read_chunk_header(ByteReader& in);
// Only returns layouts that are safe to use.
[[nodiscard]] SpectrumLayout read_layout(ByteReader& in);

} // namespace specan::recording
