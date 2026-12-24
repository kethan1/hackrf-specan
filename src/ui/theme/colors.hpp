#pragma once

#include <QColor>

#include "core/bandplan/band_plan.hpp"
#include "display/trace_set.hpp"

// Gray surfaces with two colors that mean something: blue is what the radio receives, amber is what
// can be operated.
namespace specan::ui::colors {

// Surfaces, from the lowest to the highest.
inline constexpr QColor PLOT{15, 15, 16};
inline constexpr QColor WINDOW{20, 20, 21};
inline constexpr QColor PANEL{25, 25, 27};
inline constexpr QColor CONTROL{35, 35, 37};
inline constexpr QColor CONTROL_HOVER{45, 45, 48};

inline constexpr QColor HAIRLINE{237, 237, 237, 22};
inline constexpr QColor GRID{237, 237, 237, 20};

inline constexpr QColor TEXT{237, 237, 237};
inline constexpr QColor SECONDARY_TEXT{161, 161, 166};
inline constexpr QColor MUTED_TEXT{133, 133, 139};
inline constexpr QColor DISABLED_TEXT{88, 88, 93};

inline constexpr QColor DATA{92, 192, 230};
inline constexpr QColor ACCENT{240, 166, 90};
inline constexpr QColor ON_ACCENT{28, 19, 9};
inline constexpr QColor SELECTION{104, 74, 40};

inline constexpr QColor RUNNING{76, 195, 138};
inline constexpr QColor WARNING{198, 52, 58};

[[nodiscard]] QColor trace(TraceKind kind);
[[nodiscard]] QColor service(BandCategory category);

} // namespace specan::ui::colors
