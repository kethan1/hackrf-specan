#include "ui/theme/icons.hpp"

#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>
#include <algorithm>
#include <initializer_list>
#include <utility>

#include "ui/theme/colors.hpp"

namespace specan::ui {
namespace {

constexpr int GRID_SIZE = 16;
constexpr qreal STROKE = 1.5;

QPainterPath line(std::initializer_list<QPointF> points) {
    QPainterPath path;
    path.addPolygon(QPolygonF(points));
    return path;
}

QPainterPath outline(Icon icon) {
    QPainterPath path;
    switch (icon) {
    case Icon::run:
        path = line({{5, 3}, {13, 8}, {5, 13}});
        path.closeSubpath();
        break;
    case Icon::stop:
        path.addRoundedRect(QRectF(4, 4, 8, 8), 1, 1);
        break;
    case Icon::hold:
        path = line({{6, 4}, {6, 12}});
        path.addPath(line({{10, 4}, {10, 12}}));
        break;
    case Icon::record:
        path.addEllipse(QPointF(8, 8), 4, 4);
        break;
    case Icon::remove:
        path = line({{5, 5}, {11, 11}});
        path.addPath(line({{11, 5}, {5, 11}}));
        break;
    case Icon::chevron_down:
        path = line({{5, 6.5}, {8, 9.5}, {11, 6.5}});
        break;
    case Icon::chevron_up:
        path = line({{5, 9.5}, {8, 6.5}, {11, 9.5}});
        break;
    case Icon::check:
        path = line({{4, 8.5}, {7, 11.5}, {12, 5}});
        break;
    }
    return path;
}

bool is_solid(Icon icon) {
    return icon == Icon::run || icon == Icon::stop || icon == Icon::record;
}

template <typename Draw> QIcon render(Draw draw, const QColor& color) {
    QIcon icon;
    for (const int ratio : {1, 2, 3}) {
        for (const auto& [mode, shade] :
             {std::pair{QIcon::Normal, color}, std::pair{QIcon::Disabled, colors::DISABLED_TEXT}}) {
            QPixmap pixmap(GRID_SIZE * ratio, GRID_SIZE * ratio);
            pixmap.setDevicePixelRatio(ratio);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            draw(painter, shade);
            painter.end();
            icon.addPixmap(pixmap, mode);
        }
    }
    return icon;
}

QIcon make_swatch(const QColor& color) {
    return render(
        [](QPainter& painter, const QColor& shade) {
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(shade);
            painter.drawRoundedRect(QRectF(2, 6, 12, 4), 2, 2);
        },
        color);
}

} // namespace

void draw_icon(QPainter& painter, const QRectF& area, Icon icon, const QColor& color) {
    const qreal scale = std::min(area.width(), area.height()) / GRID_SIZE;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(area.center() - QPointF(GRID_SIZE, GRID_SIZE) * scale / 2);
    painter.scale(scale, scale);
    painter.setPen(QPen(color, STROKE, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(is_solid(icon) ? QBrush(color) : Qt::NoBrush);
    painter.drawPath(outline(icon));
    painter.restore();
}

QIcon make_icon(Icon icon, const QColor& color) {
    return render(
        [icon](QPainter& painter, const QColor& shade) {
            draw_icon(painter, QRectF(0, 0, GRID_SIZE, GRID_SIZE), icon, shade);
        },
        color);
}

QIcon make_dot(const QColor& color) {
    return render(
        [](QPainter& painter, const QColor& shade) {
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(shade);
            painter.drawEllipse(QPointF(8, 8), 4, 4);
        },
        color);
}

void add_swatch(QCheckBox& box, const QColor& color) {
    const auto show = [&box, on = make_swatch(color), off = make_swatch(colors::CONTROL_HOVER)](
                          bool checked) { box.setIcon(checked ? on : off); };
    QObject::connect(&box, &QCheckBox::toggled, &box, show);
    show(box.isChecked());
}

} // namespace specan::ui
