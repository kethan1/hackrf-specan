#include "recording/reader.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace specan::recording {
namespace {

std::array<float, 256> make_level_table() {
    std::array<float, 256> table{};
    for (std::size_t level = 0; level < table.size(); ++level) {
        table[level] = std::pow(10.0F, (static_cast<float>(level) - 255.0F) / 20.0F);
    }
    return table;
}

const std::array<float, 256> LEVEL_TO_POWER = make_level_table();

} // namespace

Reader::Reader(const std::filesystem::path& path) : file_(path, std::ios::binary) {
    std::error_code error;
    const std::uint64_t file_size = std::filesystem::file_size(path, error);
    if (!file_ || error) {
        throw RecordingError("Could not open " + path.string() + ".");
    }
    if (file_size < HEADER_BYTES) {
        throw RecordingError("This is not a recording.");
    }

    ByteReader header(load(0, HEADER_BYTES));
    header_ = read_header(header);
    index_chunks(file_size);
    if (chunks_.empty()) {
        throw RecordingError("The recording is empty.");
    }
}

void Reader::index_chunks(std::uint64_t file_size) {
    std::uint64_t offset = HEADER_BYTES;
    while (file_size - offset >= CHUNK_HEADER_BYTES) {
        ByteReader header_bytes(load(offset, CHUNK_HEADER_BYTES));
        const ChunkHeader header = read_chunk_header(header_bytes);
        offset += CHUNK_HEADER_BYTES;
        if (header.payload_bytes > file_size - offset) {
            return;
        }

        const auto last_time = chunks_.empty() ? std::chrono::microseconds(0) : length();
        if (header.time < last_time) {
            throw RecordingError("The recording is damaged.");
        }
        if (header.kind == ChunkKind::layout) {
            ByteReader payload(load(offset, header.payload_bytes));
            layouts_.push_back(std::make_shared<const SpectrumLayout>(read_layout(payload)));
        } else if (header.kind == ChunkKind::spectrum && !layouts_.empty()) {
            chunks_.push_back({.offset = offset,
                               .payload_bytes = header.payload_bytes,
                               .layout = static_cast<std::uint32_t>(layouts_.size() - 1),
                               .time = header.time});
        }
        offset += header.payload_bytes;
    }
}

std::size_t Reader::chunk_at(std::chrono::microseconds time) const noexcept {
    const auto found = std::ranges::lower_bound(chunks_, time, {}, &Chunk::time);
    return std::min(static_cast<std::size_t>(found - chunks_.begin()), chunks_.size() - 1);
}

void Reader::read(std::size_t chunk, SpectrumConsumer& consumer, SpectrumConsumer::TimePoint time) {
    const std::uint32_t bin_count = layout_of(chunk)->bin_count;

    ByteReader payload(load(chunks_[chunk].offset, chunks_[chunk].payload_bytes));
    while (!payload.is_empty()) {
        const std::uint32_t first_bin = payload.u32();
        const std::uint32_t count = payload.u32();
        if (count == 0) {
            consumer.end_sweep(time);
            continue;
        }
        if (first_bin >= bin_count || count > bin_count - first_bin) {
            throw RecordingError("The recording is damaged.");
        }
        power_.resize(count);
        std::ranges::transform(payload.take(count), power_.begin(), [](std::byte level) {
            return LEVEL_TO_POWER[std::to_integer<std::size_t>(level)];
        });
        consumer.update(first_bin, power_);
    }
}

std::span<const std::byte> Reader::load(std::uint64_t offset, std::size_t size) {
    buffer_.resize(size);
    file_.clear();
    file_.seekg(static_cast<std::streamoff>(offset));
    if (!file_.read(reinterpret_cast<char*>(buffer_.data()), static_cast<std::streamsize>(size))) {
        throw RecordingError("The recording could not be read.");
    }
    return buffer_;
}

} // namespace specan::recording
