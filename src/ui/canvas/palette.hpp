#pragma once

#include <QColor>
#include <QImage>
#include <QString>
#include <array>

#include "core/bandplan/band_plan.hpp"
#include "display/trace_set.hpp"

namespace specan::ui {

enum class Palette {
    thermal,
    viridis,
    gray,
};
inline constexpr std::array PALETTES{Palette::thermal, Palette::viridis, Palette::gray};

[[nodiscard]] QString palette_name(Palette palette);

// One row of pixels from the weakest to the strongest level.
[[nodiscard]] QImage render_palette(Palette palette);

namespace colors {

inline constexpr QColor PLOT_BACKGROUND{13, 16, 20};
inline constexpr QColor GRID{255, 255, 255, 28};
inline constexpr QColor LABEL{160, 170, 180};
inline constexpr QColor LABEL_BACKGROUND{13, 16, 20, 170};
inline constexpr QColor CURSOR{255, 255, 255, 150};

[[nodiscard]] QColor trace(TraceKind kind);
[[nodiscard]] QColor service(BandCategory category);

} // namespace colors

} // namespace specan::ui
