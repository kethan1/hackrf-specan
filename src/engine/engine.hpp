#pragma once

#include <functional>

#include "core/plan/sweep_config.hpp"
#include "device/radio.hpp"
#include "engine/processing_thread.hpp"
#include "engine/radio_supervisor.hpp"
#include "specan/core/spectrum/spectrum_consumer.hpp"

namespace specan {

// Runs a radio and feeds a consumer with its spectrum. No function waits for the hardware.
class Engine {
  public:
    // `on_status_change` runs on a thread of the engine.
    Engine(RadioFactory open_radio, SpectrumConsumer& consumer,
           std::function<void()> on_status_change = {});

    // Throws PlanError, and changes nothing, if the radio cannot do what is asked for.
    void configure(const SweepConfig& config);
    void set_gain(const GainSettings& gain);

    void start();
    void stop();

    // Calls the consumer's flush() from its usual thread.
    void refresh() noexcept;

    [[nodiscard]] std::shared_ptr<const SweepPlan> plan() const noexcept {
        return request_.plan;
    }
    [[nodiscard]] bool is_started() const noexcept {
        return request_.running;
    }
    [[nodiscard]] EngineStatus status() const;
    [[nodiscard]] ProcessingStats stats() const noexcept;
    [[nodiscard]] int take_peak_magnitude() noexcept;

  private:
    RadioSupervisor::Request request_;
    ProcessingThread processing_;
    // Stops feeding the processing thread before that one is destroyed.
    RadioSupervisor supervisor_;
};

} // namespace specan
