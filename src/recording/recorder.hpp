#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "core/acquisition/spectrum_consumer.hpp"
#include "recording/format.hpp"

namespace specan::recording {

// Writes a spectrum to a file from a thread of its own, so that a slow disk does not hold up the
// caller. If the disk cannot keep up at all, parts of the spectrum are left out.
class Recorder final : public SpectrumConsumer {
  public:
    struct Status {
        std::chrono::microseconds length{0};
        std::uint64_t bytes = 0;
        std::uint64_t skipped_chunks = 0;
        // The disk is full or gone, and nothing is recorded any more.
        bool has_failed = false;
    };

    // Throws RecordingError if the file cannot be created.
    explicit Recorder(const std::filesystem::path& path);
    // Waits until everything is on the disk.
    ~Recorder() override;

    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    void begin(std::shared_ptr<const SpectrumLayout> layout) override;
    void update(std::uint32_t first_bin, std::span<const float> power) override;
    void end_sweep(TimePoint time) override;
    void flush(TimePoint time) override;

    [[nodiscard]] Status status() const noexcept;

  private:
    [[nodiscard]] std::chrono::microseconds time_since_start(TimePoint time) noexcept;
    void finish_chunk(ChunkKind kind, std::chrono::microseconds time);
    void enqueue(ChunkKind kind, Bytes bytes);
    void write_queue();

    // Owned by the thread that delivers the spectrum.
    Bytes payload_;
    std::optional<TimePoint> start_;
    TimePoint chunk_start_;

    std::ofstream file_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Bytes> queue_;
    std::size_t queued_bytes_ = 0;
    bool is_closing_ = false;

    std::atomic<std::int64_t> length_us_ = 0;
    std::atomic<std::uint64_t> written_bytes_ = 0;
    std::atomic<std::uint64_t> skipped_chunks_ = 0;
    std::atomic<bool> has_failed_ = false;

    std::thread thread_;
};

} // namespace specan::recording
