#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

#include "core/plan/sweep_plan.hpp"
#include "device/gain_settings.hpp"
#include "device/radio.hpp"
#include "engine/processing_thread.hpp"

namespace specan {

enum class EngineState {
    stopped,
    // Waiting for a radio that can be used. The message says what is missing.
    searching,
    starting,
    running,
};

struct EngineStatus {
    EngineState state = EngineState::stopped;
    std::string message;
    std::optional<RadioInfo> radio;

    friend bool operator==(const EngineStatus& a, const EngineStatus& b) {
        return a.state == b.state && a.message == b.message &&
               a.radio.has_value() == b.radio.has_value();
    }
};

// Drives the radio towards the latest request from a thread of its own, since the hardware may take
// arbitrarily long to answer. Requests that are overtaken by a newer one are skipped.
class RadioSupervisor {
  public:
    struct Request {
        std::shared_ptr<const SweepPlan> plan;
        GainSettings gain;
        bool running = false;
    };

    RadioSupervisor(RadioFactory open_radio, ProcessingThread& processing,
                    std::function<void()> on_status_change);

    void submit(Request request);
    [[nodiscard]] EngineStatus status() const;

  private:
    using Clock = std::chrono::steady_clock;

    void run(const std::stop_token& stop);

    // Returns how long to wait before looking at the radio again.
    std::chrono::milliseconds reconcile(const Request& request);
    void open_radio();
    void close_radio() noexcept;
    void apply_gain(const GainSettings& gain);
    void restart_stream(const std::shared_ptr<const SweepPlan>& plan);
    void stop_stream();
    void check_stream(const std::shared_ptr<const SweepPlan>& plan);
    void set_status(EngineState state, std::string message = {});

    RadioFactory factory_;
    ProcessingThread& processing_;
    std::function<void()> on_status_change_;

    // Owned by the supervisor's thread.
    std::unique_ptr<Radio> radio_;
    std::optional<GainSettings> gain_;
    std::shared_ptr<const SweepPlan> streaming_plan_;
    std::uint64_t seen_transfers_ = 0;
    Clock::time_point last_transfer_;
    int stalls_ = 0;

    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    Request request_;
    bool has_new_request_ = false;
    EngineStatus status_;

    std::jthread thread_;
};

} // namespace specan
