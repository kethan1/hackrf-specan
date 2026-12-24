#pragma once

#include <QFont>

namespace specan::ui {

// Sets the colors and the style of all controls.
void apply_theme();

// The system's fixed-width font, in which figures keep their place while they change.
[[nodiscard]] QFont figure_font();
// For labels along an axis.
[[nodiscard]] QFont small_figure_font();
[[nodiscard]] QFont heading_font();

} // namespace specan::ui
