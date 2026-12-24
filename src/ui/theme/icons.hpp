#pragma once

#include <QCheckBox>
#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QRectF>

namespace specan::ui {

enum class Icon {
    run,
    stop,
    hold,
    record,
    remove,
    chevron_down,
    chevron_up,
    check,
};

// Line icons on a grid of 16 with one stroke width.
void draw_icon(QPainter& painter, const QRectF& area, Icon icon, const QColor& color);

[[nodiscard]] QIcon make_icon(Icon icon, const QColor& color);

// Shows a short line next to a switch, which only has this color while the switch is on.
void add_swatch(QCheckBox& box, const QColor& color);
[[nodiscard]] QIcon make_dot(const QColor& color);

} // namespace specan::ui
