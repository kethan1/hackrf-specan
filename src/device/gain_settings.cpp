#include "device/gain_settings.hpp"

#include <algorithm>

namespace specan {
namespace {

int round_down(int value, int step, int maximum) {
    return std::clamp(value, 0, maximum) / step * step;
}

} // namespace

GainSettings GainSettings::supported() const noexcept {
    GainSettings result = *this;
    result.lna_db = round_down(lna_db, LNA_STEP_DB, LNA_MAX_DB);
    result.vga_db = round_down(vga_db, VGA_STEP_DB, VGA_MAX_DB);
    return result;
}

} // namespace specan
