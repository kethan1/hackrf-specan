#include "engine/radio_supervisor.hpp"

#include <utility>

namespace specan {
namespace {

using namespace std::chrono_literals;

constexpr std::chrono::milliseconds RETRY_INTERVAL = 1s;
constexpr std::chrono::milliseconds CHECK_INTERVAL = 100ms;

// A working radio sends a transfer at least every 20 ms.
constexpr std::chrono::milliseconds STALL_TIMEOUT = 500ms;
constexpr int STALLS_BEFORE_RESET = 2;

} // namespace

RadioSupervisor::RadioSupervisor(RadioFactory open_radio, ProcessingThread& processing,
                                 std::function<void()> on_status_change)
    : factory_(std::move(open_radio)), processing_(processing),
      on_status_change_(std::move(on_status_change)),
      thread_([this](const std::stop_token& stop) { run(stop); }) {}

void RadioSupervisor::submit(Request request) {
    {
        const std::lock_guard lock(mutex_);
        request_ = std::move(request);
        has_new_request_ = true;
    }
    wake_.notify_one();
}

EngineStatus RadioSupervisor::status() const {
    const std::lock_guard lock(mutex_);
    return status_;
}

void RadioSupervisor::run(const std::stop_token& stop) {
    std::unique_lock lock(mutex_);
    while (!stop.stop_requested()) {
        has_new_request_ = false;
        const Request request = request_;

        lock.unlock();
        const std::chrono::milliseconds pause = reconcile(request);
        lock.lock();

        wake_.wait_for(lock, stop, pause, [this] { return has_new_request_; });
    }
    lock.unlock();
    close_radio();
}

std::chrono::milliseconds RadioSupervisor::reconcile(const Request& request) {
    try {
        if (!request.running || !request.plan) {
            stop_stream();
            set_status(EngineState::stopped);
            return RETRY_INTERVAL;
        }
        if (!radio_) {
            open_radio();
        }
        if (gain_ != request.gain) {
            apply_gain(request.gain);
        }
        if (streaming_plan_ != request.plan) {
            restart_stream(request.plan);
        } else {
            check_stream(request.plan);
        }
        return CHECK_INTERVAL;
    } catch (const RadioError& error) {
        close_radio();
        set_status(EngineState::searching, error.what());
        return RETRY_INTERVAL;
    }
}

void RadioSupervisor::open_radio() {
    radio_ = factory_();

    const std::lock_guard lock(mutex_);
    status_.radio = radio_->info();
}

void RadioSupervisor::close_radio() noexcept {
    // Closing also ends the stream, so it does not matter if the radio can no longer be told to.
    try {
        stop_stream();
    } catch (const RadioError&) {
        streaming_plan_.reset();
    }
    radio_.reset();
    gain_.reset();

    const std::lock_guard lock(mutex_);
    status_.radio.reset();
}

void RadioSupervisor::apply_gain(const GainSettings& gain) {
    radio_->set_gain(gain);
    gain_ = gain;
}

void RadioSupervisor::restart_stream(const std::shared_ptr<const SweepPlan>& plan) {
    stop_stream();
    set_status(EngineState::starting);

    processing_.set_plan(plan);
    seen_transfers_ = processing_.stats().transfers;
    last_transfer_ = Clock::now();
    radio_->start(*plan, processing_);
    streaming_plan_ = plan;
}

void RadioSupervisor::stop_stream() {
    if (std::exchange(streaming_plan_, nullptr)) {
        radio_->stop();
    }
}

void RadioSupervisor::check_stream(const std::shared_ptr<const SweepPlan>& plan) {
    const std::uint64_t transfers = processing_.stats().transfers;
    const auto now = Clock::now();

    if (transfers != seen_transfers_) {
        seen_transfers_ = transfers;
        last_transfer_ = now;
        stalls_ = 0;
        set_status(EngineState::running);
        return;
    }
    if (radio_->is_streaming() && now - last_transfer_ < STALL_TIMEOUT) {
        return;
    }

    if (++stalls_ < STALLS_BEFORE_RESET) {
        restart_stream(plan);
    } else {
        stalls_ = 0;
        radio_->reset();
        throw RadioError(RadioError::Kind::failed,
                         "The HackRF stopped sending data and is being reset.");
    }
}

void RadioSupervisor::set_status(EngineState state, std::string message) {
    {
        const std::lock_guard lock(mutex_);
        if (state == status_.state && message == status_.message) {
            return;
        }
        status_.state = state;
        status_.message = std::move(message);
    }
    if (on_status_change_) {
        on_status_change_();
    }
}

} // namespace specan
