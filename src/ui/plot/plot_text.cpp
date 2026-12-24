#include "ui/plot/plot_text.hpp"

#include <algorithm>
#include <cmath>

namespace specan::ui {

QString frequency_text(double frequency_hz, double resolution_hz) {
    const bool is_giga = frequency_hz >= 1e9;
    const double unit = is_giga ? 1e9 : 1e6;
    const int decimals =
        std::clamp(static_cast<int>(std::ceil(std::log10(unit / resolution_hz) - 0.01)), 0, 9);
    return QString::number(frequency_hz / unit, 'f', decimals) + (is_giga ? " GHz" : " MHz");
}

QString level_text(double level_db) {
    return QString("%1 dB").arg(level_db, 0, 'f', 1);
}

QString duration_text(double seconds) {
    const bool is_short = seconds < 1.0;
    const double value = is_short ? seconds * 1e3 : seconds;
    return QString::number(value, 'f', value < 100.0 ? 1 : 0) + (is_short ? " ms" : " s");
}

} // namespace specan::ui
