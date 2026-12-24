#pragma once

#include <cstdint>

namespace specan {

// The visible part of the spectrum as fractions of its whole width, and the pixels it fills.
struct Viewport {
    double left = 0.0;
    double right = 1.0;
    std::uint32_t columns = 1024;

    friend bool operator==(const Viewport&, const Viewport&) = default;
};

} // namespace specan
