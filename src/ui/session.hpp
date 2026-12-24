#pragma once

#include <QObject>
#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>

#include "display/display_pipeline.hpp"
#include "engine/engine.hpp"
#include "recording/player.hpp"
#include "recording/recording_tap.hpp"

namespace specan::ui {

// Brings the engine's results to the GUI thread. All functions belong to that thread and none of
// them waits for the hardware.
class Session final : public QObject {
    Q_OBJECT

  public:
    explicit Session(RadioFactory open_radio, QObject* parent = nullptr);
    ~Session() override;

    // Throws PlanError, and changes nothing, if the radio cannot do what is asked for.
    void configure(const SweepConfig& config);
    void set_gain(const GainSettings& gain);
    void set_running(bool running);

    void apply(const DisplaySettings& settings);
    void restart_traces();

    // Throws RecordingError if the file cannot be created.
    void start_recording(const std::filesystem::path& path);
    void stop_recording();
    // Nothing if no recording is running.
    [[nodiscard]] std::optional<recording::Recorder::Status> recording_status() const;

    // Shows a recording in place of what the radio receives. Throws RecordingError, and changes
    // nothing, if the file cannot be played.
    void open_recording(const std::filesystem::path& path);
    void close_recording();
    // Null unless a recording is open.
    [[nodiscard]] recording::Player* player() noexcept;

    [[nodiscard]] const Engine& engine() const noexcept {
        return engine_;
    }
    [[nodiscard]] int take_peak_magnitude() noexcept {
        return engine_.take_peak_magnitude();
    }

  signals:
    // The frame stays valid until the next one arrives. It is null when there is nothing to show.
    void frame_arrived(const specan::DisplayFrame* frame);
    void status_changed();

  private:
    struct Playback;

    void announce_frame();
    void deliver_frame();

    std::atomic<bool> frame_is_announced_ = false;
    DisplaySettings settings_;
    DisplayPipeline live_;
    recording::RecordingTap tap_;
    // The threads of these two use everything above.
    Engine engine_;
    std::unique_ptr<Playback> playback_;
};

} // namespace specan::ui
