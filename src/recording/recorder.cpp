#include "recording/recorder.hpp"

#include <algorithm>
#include <utility>

#include "core/dsp/kernels.hpp"

namespace specan::recording {
namespace {

// Short enough for smooth playback, long enough to keep the overhead per chunk small.
constexpr std::chrono::milliseconds CHUNK_LENGTH{25};
constexpr std::size_t MAX_CHUNK_BYTES = 16 << 20;

constexpr std::size_t MAX_QUEUED_BYTES = 64 << 20;

} // namespace

Recorder::Recorder(const std::filesystem::path& path)
    : file_(path, std::ios::binary | std::ios::trunc) {
    if (!file_) {
        throw RecordingError("Could not create " + path.string() + ".");
    }

    Bytes header;
    ByteWriter writer(header);
    write_header(writer, {.started_at = std::chrono::system_clock::now()});
    queued_bytes_ = header.size();
    queue_.push_back(std::move(header));

    thread_ = std::thread([this] { write_queue(); });
}

Recorder::~Recorder() {
    if (!payload_.empty()) {
        finish_chunk(ChunkKind::spectrum, std::chrono::microseconds(length_us_));
    }
    {
        const std::lock_guard lock(mutex_);
        is_closing_ = true;
    }
    wake_.notify_one();
    thread_.join();
}

void Recorder::begin(std::shared_ptr<const SpectrumLayout> layout) {
    const std::chrono::microseconds time(length_us_);
    if (!payload_.empty()) {
        finish_chunk(ChunkKind::spectrum, time);
    }
    ByteWriter writer(payload_);
    write_layout(writer, *layout);
    finish_chunk(ChunkKind::layout, time);
}

void Recorder::update(std::uint32_t first_bin, std::span<const float> power) {
    ByteWriter writer(payload_);
    writer.u32(first_bin);
    writer.u32(static_cast<std::uint32_t>(power.size()));

    const std::span<std::byte> bytes = writer.reserve(power.size());
    kernels::to_levels(power, {reinterpret_cast<std::uint8_t*>(bytes.data()), bytes.size()});
}

void Recorder::end_sweep(TimePoint /*time*/) {
    ByteWriter writer(payload_);
    writer.u32(0);
    writer.u32(0);
}

void Recorder::flush(TimePoint time) {
    if (payload_.empty()) {
        return;
    }
    const std::chrono::microseconds elapsed = time_since_start(time);
    length_us_.store(elapsed.count(), std::memory_order_relaxed);

    if (time - chunk_start_ >= CHUNK_LENGTH || payload_.size() >= MAX_CHUNK_BYTES) {
        chunk_start_ = time;
        finish_chunk(ChunkKind::spectrum, elapsed);
    }
}

Recorder::Status Recorder::status() const noexcept {
    return {
        .length = std::chrono::microseconds(length_us_.load(std::memory_order_relaxed)),
        .bytes = written_bytes_.load(std::memory_order_relaxed),
        .skipped_chunks = skipped_chunks_.load(std::memory_order_relaxed),
        .has_failed = has_failed_.load(std::memory_order_relaxed),
    };
}

std::chrono::microseconds Recorder::time_since_start(TimePoint time) noexcept {
    if (!start_) {
        start_ = time;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(time - *start_);
    return std::max(elapsed, std::chrono::microseconds(length_us_));
}

void Recorder::finish_chunk(ChunkKind kind, std::chrono::microseconds time) {
    Bytes chunk;
    chunk.reserve(CHUNK_HEADER_BYTES + payload_.size());
    ByteWriter writer(chunk);
    write_chunk_header(
        writer,
        {.kind = kind, .payload_bytes = static_cast<std::uint32_t>(payload_.size()), .time = time});
    chunk.insert(chunk.end(), payload_.begin(), payload_.end());
    payload_.clear();
    enqueue(kind, std::move(chunk));
}

void Recorder::enqueue(ChunkKind kind, Bytes bytes) {
    {
        const std::lock_guard lock(mutex_);
        // What follows a layout makes no sense without it.
        if (kind != ChunkKind::layout && queued_bytes_ + bytes.size() > MAX_QUEUED_BYTES) {
            skipped_chunks_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        queued_bytes_ += bytes.size();
        queue_.push_back(std::move(bytes));
    }
    wake_.notify_one();
}

void Recorder::write_queue() {
    std::unique_lock lock(mutex_);
    while (true) {
        wake_.wait(lock, [this] { return is_closing_ || !queue_.empty(); });
        if (queue_.empty()) {
            return;
        }
        const Bytes bytes = std::move(queue_.front());
        queue_.pop_front();
        lock.unlock();

        if (file_.write(reinterpret_cast<const char*>(bytes.data()),
                        static_cast<std::streamsize>(bytes.size()))) {
            written_bytes_.fetch_add(bytes.size(), std::memory_order_relaxed);
        } else {
            has_failed_.store(true, std::memory_order_relaxed);
        }

        lock.lock();
        queued_bytes_ -= bytes.size();
    }
}

} // namespace specan::recording
