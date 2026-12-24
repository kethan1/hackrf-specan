#pragma once

#include <memory>
#include <vector>

#include "device/radio.hpp"
#include "device/signal_scene.hpp"

namespace specan {

// Delivers a synthetic scene in the same format and at the same pace as a HackRF.
[[nodiscard]] std::unique_ptr<Radio>
make_simulated_radio(std::vector<Emitter> emitters = make_demo_emitters());

} // namespace specan
