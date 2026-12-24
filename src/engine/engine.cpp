#include "engine/engine.hpp"

#include <utility>

namespace specan {

Engine::Engine(RadioFactory open_radio, SpectrumConsumer& consumer,
               std::function<void()> on_status_change)
    : processing_(consumer),
      supervisor_(std::move(open_radio), processing_, std::move(on_status_change)) {}

void Engine::configure(const SweepConfig& config) {
    request_.plan = std::make_shared<const SweepPlan>(make_sweep_plan(config));
    supervisor_.submit(request_);
}

void Engine::set_gain(const GainSettings& gain) {
    request_.gain = gain;
    supervisor_.submit(request_);
}

void Engine::start() {
    request_.running = true;
    supervisor_.submit(request_);
}

void Engine::stop() {
    request_.running = false;
    supervisor_.submit(request_);
}

void Engine::refresh() noexcept {
    processing_.refresh();
}

EngineStatus Engine::status() const {
    return supervisor_.status();
}

ProcessingStats Engine::stats() const noexcept {
    return processing_.stats();
}

int Engine::take_peak_magnitude() noexcept {
    return processing_.take_peak_magnitude();
}

} // namespace specan
