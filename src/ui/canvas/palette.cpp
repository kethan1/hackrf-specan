#include "ui/canvas/palette.hpp"

#include <QObject>

#include <algorithm>
#include <cmath>
#include <span>

namespace specan::ui {
namespace {

constexpr int PALETTE_SIZE = 256;

// Evenly spaced from the weakest to the strongest level.
constexpr std::array THERMAL{
    qRgb(0, 0, 0),       qRgb(0, 0, 31),      qRgb(0, 0, 63),      qRgb(0, 0, 94),
    qRgb(0, 0, 125),     qRgb(0, 0, 157),     qRgb(32, 0, 188),    qRgb(74, 0, 171),
    qRgb(116, 17, 97),   qRgb(164, 47, 26),   qRgb(217, 77, 0),    qRgb(255, 107, 18),
    qRgb(255, 137, 65),  qRgb(255, 168, 112), qRgb(255, 198, 159), qRgb(255, 228, 206),
    qRgb(255, 255, 255),
};
constexpr std::array VIRIDIS{
    qRgb(68, 1, 84),    qRgb(72, 40, 120),  qRgb(62, 74, 137),  qRgb(49, 104, 142),
    qRgb(38, 130, 142), qRgb(31, 158, 137), qRgb(53, 183, 121), qRgb(109, 205, 89),
    qRgb(180, 222, 44), qRgb(253, 231, 37),
};
constexpr std::array GRAY{qRgb(0, 0, 0), qRgb(255, 255, 255)};

std::span<const QRgb> stops(Palette palette) {
    switch (palette) {
    case Palette::viridis:
        return VIRIDIS;
    case Palette::gray:
        return GRAY;
    case Palette::thermal:
        break;
    }
    return THERMAL;
}

QRgb mix(QRgb from, QRgb to, double weight) {
    const auto channel = [weight](int a, int b) {
        return static_cast<int>(std::lround(a + weight * (b - a)));
    };
    return qRgb(channel(qRed(from), qRed(to)), channel(qGreen(from), qGreen(to)),
                channel(qBlue(from), qBlue(to)));
}

} // namespace

QString palette_name(Palette palette) {
    switch (palette) {
    case Palette::viridis:
        return QObject::tr("Viridis");
    case Palette::gray:
        return QObject::tr("Gray");
    case Palette::thermal:
        break;
    }
    return QObject::tr("Thermal");
}

QImage render_palette(Palette palette) {
    const std::span<const QRgb> colors = stops(palette);

    QImage image(PALETTE_SIZE, 1, QImage::Format_RGBA8888);
    for (int x = 0; x < PALETTE_SIZE; ++x) {
        const double position =
            static_cast<double>(x) / (PALETTE_SIZE - 1) * static_cast<double>(colors.size() - 1);
        const auto below = std::min(static_cast<std::size_t>(position), colors.size() - 2);
        image.setPixel(
            x, 0, mix(colors[below], colors[below + 1], position - static_cast<double>(below)));
    }
    return image;
}

QColor colors::trace(TraceKind kind) {
    switch (kind) {
    case TraceKind::average:
        return {240, 240, 240};
    case TraceKind::max_hold:
        return {240, 140, 60};
    case TraceKind::min_hold:
        return {90, 140, 230};
    case TraceKind::live:
        break;
    }
    return {90, 200, 170};
}

QColor colors::service(BandCategory category) {
    switch (category) {
    case BandCategory::cellular_uplink:
        return {150, 95, 175};
    case BandCategory::wifi_and_ism:
        return {60, 130, 190};
    case BandCategory::broadcast:
        return {190, 120, 50};
    case BandCategory::aviation_and_marine:
        return {70, 155, 160};
    case BandCategory::two_way_radio:
        return {150, 140, 60};
    case BandCategory::amateur_radio:
        return {95, 150, 75};
    case BandCategory::satellite_navigation:
        return {130, 135, 145};
    case BandCategory::cellular_downlink:
        break;
    }
    return {195, 80, 110};
}

} // namespace specan::ui
