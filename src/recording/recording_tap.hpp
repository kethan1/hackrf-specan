#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>

#include "core/acquisition/spectrum_consumer.hpp"
#include "recording/recorder.hpp"

namespace specan::recording {

// Passes a spectrum on to a consumer and, on demand, to a file as well. start(), stop() and
// status() may be called from any thread.
class RecordingTap final : public SpectrumConsumer {
  public:
    explicit RecordingTap(SpectrumConsumer& consumer) : consumer_(consumer) {}

    // Throws RecordingError if the file cannot be created.
    void start(const std::filesystem::path& path);
    void stop();
    // Nothing if no recording is running.
    [[nodiscard]] std::optional<Recorder::Status> status() const;

    void begin(std::shared_ptr<const SpectrumLayout> layout) override;
    void update(std::uint32_t first_bin, std::span<const float> power) override;
    void end_sweep(TimePoint time) override;
    void flush(TimePoint time) override;

  private:
    SpectrumConsumer& consumer_;

    mutable std::mutex mutex_;
    std::unique_ptr<Recorder> recorder_;
    std::shared_ptr<const SpectrumLayout> layout_;
};

} // namespace specan::recording
