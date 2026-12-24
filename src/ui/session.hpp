#pragma once

#include <QObject>
#include <atomic>

#include "display/display_pipeline.hpp"
#include "engine/engine.hpp"

namespace specan::ui {

// Brings the engine's results to the GUI thread. All functions belong to that thread and none of
// them waits for the hardware.
class Session final : public QObject {
    Q_OBJECT

  public:
    explicit Session(RadioFactory open_radio, QObject* parent = nullptr);

    // Throws PlanError, and changes nothing, if the radio cannot do what is asked for.
    void configure(const SweepConfig& config);
    void set_gain(const GainSettings& gain);
    void set_running(bool running);

    void apply(const DisplaySettings& settings);
    void restart_traces();

    [[nodiscard]] const Engine& engine() const noexcept {
        return engine_;
    }
    [[nodiscard]] int take_peak_magnitude() noexcept {
        return engine_.take_peak_magnitude();
    }

  signals:
    // The frame stays valid until the next one arrives.
    void frame_arrived(const specan::DisplayFrame* frame);
    void status_changed();

  private:
    void announce_frame();
    void deliver_frame();

    std::atomic<bool> frame_is_announced_ = false;
    DisplayPipeline pipeline_;
    // Destroyed first, since its threads use everything above.
    Engine engine_;
};

} // namespace specan::ui
