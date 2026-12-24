#pragma once

#include <cstdint>

namespace specan {

struct IqSample {
    std::int8_t i;
    std::int8_t q;
};

} // namespace specan
