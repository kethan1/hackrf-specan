#include "recording/recording_tap.hpp"

#include <utility>

namespace specan::recording {

void RecordingTap::start(const std::filesystem::path& path) {
    auto recorder = std::make_unique<Recorder>(path);

    const std::lock_guard lock(mutex_);
    if (layout_) {
        recorder->begin(layout_);
    }
    std::swap(recorder_, recorder);
}

void RecordingTap::stop() {
    std::unique_ptr<Recorder> finished;
    const std::lock_guard lock(mutex_);
    std::swap(recorder_, finished);
}

std::optional<Recorder::Status> RecordingTap::status() const {
    const std::lock_guard lock(mutex_);
    return recorder_ ? std::optional(recorder_->status()) : std::nullopt;
}

void RecordingTap::begin(std::shared_ptr<const SpectrumLayout> layout) {
    {
        const std::lock_guard lock(mutex_);
        if (recorder_ && layout != layout_) {
            recorder_->begin(layout);
        }
        layout_ = layout;
    }
    consumer_.begin(std::move(layout));
}

void RecordingTap::update(std::uint32_t first_bin, std::span<const float> power) {
    {
        const std::lock_guard lock(mutex_);
        if (recorder_) {
            recorder_->update(first_bin, power);
        }
    }
    consumer_.update(first_bin, power);
}

void RecordingTap::end_sweep(TimePoint time) {
    {
        const std::lock_guard lock(mutex_);
        if (recorder_) {
            recorder_->end_sweep(time);
        }
    }
    consumer_.end_sweep(time);
}

void RecordingTap::flush(TimePoint time) {
    {
        const std::lock_guard lock(mutex_);
        if (recorder_) {
            recorder_->flush(time);
        }
    }
    consumer_.flush(time);
}

} // namespace specan::recording
