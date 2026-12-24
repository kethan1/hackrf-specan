#pragma once

#include <QImage>
#include <QString>
#include <array>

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

} // namespace specan::ui
