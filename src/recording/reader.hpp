#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

#include "core/acquisition/spectrum_consumer.hpp"
#include "recording/format.hpp"

namespace specan::recording {

// Gives access to the spectrum chunks of a recording in any order.
class Reader {
  public:
    // Throws RecordingError if there is nothing to read.
    explicit Reader(const std::filesystem::path& path);

    [[nodiscard]] std::chrono::system_clock::time_point started_at() const noexcept {
        return header_.started_at;
    }
    [[nodiscard]] std::chrono::microseconds length() const noexcept {
        return chunks_.back().time;
    }

    [[nodiscard]] std::size_t chunk_count() const noexcept {
        return chunks_.size();
    }
    // The chunk that was being recorded at `time`, or the last one.
    [[nodiscard]] std::size_t chunk_at(std::chrono::microseconds time) const noexcept;
    [[nodiscard]] std::chrono::microseconds time_of(std::size_t chunk) const noexcept {
        return chunks_[chunk].time;
    }
    [[nodiscard]] std::uint32_t size_of(std::size_t chunk) const noexcept {
        return chunks_[chunk].payload_bytes;
    }
    // Chunks that were recorded with the same settings share one object.
    [[nodiscard]] const std::shared_ptr<const SpectrumLayout>&
    layout_of(std::size_t chunk) const noexcept {
        return layouts_[chunks_[chunk].layout];
    }

    // Passes the updates and sweeps of a chunk on to a consumer.
    void read(std::size_t chunk, SpectrumConsumer& consumer, SpectrumConsumer::TimePoint time);

  private:
    struct Chunk {
        std::uint64_t offset;
        std::uint32_t payload_bytes;
        std::uint32_t layout;
        std::chrono::microseconds time;
    };

    void index_chunks(std::uint64_t file_size);
    [[nodiscard]] std::span<const std::byte> load(std::uint64_t offset, std::size_t size);

    std::ifstream file_;
    Header header_;
    std::vector<Chunk> chunks_;
    std::vector<std::shared_ptr<const SpectrumLayout>> layouts_;
    Bytes buffer_;
    std::vector<float> power_;
};

} // namespace specan::recording
