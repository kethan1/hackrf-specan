#pragma once

#include <memory>

#include "device/radio.hpp"

namespace specan {

// Opens the first HackRF that is connected.
[[nodiscard]] std::unique_ptr<Radio> open_hackrf();

} // namespace specan
