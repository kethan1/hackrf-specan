#include "ui/theme/colors.hpp"

namespace specan::ui {

// The live trace leads. The others are told apart by how bright they are.
QColor colors::trace(TraceKind kind) {
    switch (kind) {
    case TraceKind::average:
        return {237, 237, 237};
    case TraceKind::max_hold:
        return {150, 150, 156};
    case TraceKind::min_hold:
        return {72, 112, 130};
    case TraceKind::live:
        break;
    }
    return DATA;
}

// Dull enough to stay behind the traces. The bars carry their names, so the hue only has to
// separate neighbors.
QColor colors::service(BandCategory category) {
    switch (category) {
    case BandCategory::cellular_uplink:
        return {104, 86, 124};
    case BandCategory::wifi_and_ism:
        return {70, 94, 122};
    case BandCategory::broadcast:
        return {124, 88, 66};
    case BandCategory::aviation_and_marine:
        return {62, 106, 102};
    case BandCategory::two_way_radio:
        return {108, 100, 62};
    case BandCategory::amateur_radio:
        return {80, 104, 70};
    case BandCategory::satellite_navigation:
        return {92, 92, 98};
    case BandCategory::cellular_downlink:
        break;
    }
    return {130, 74, 90};
}

} // namespace specan::ui
