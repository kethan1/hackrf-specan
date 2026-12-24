#include "ui/plot/waterfall_plot.hpp"

#include <QPainter>

#include "ui/canvas/waterfall_canvas.hpp"
#include "ui/plot/plot_overlay.hpp"
#include "ui/plot/spectrum_plot.hpp"

namespace specan::ui {
namespace {

constexpr int RIGHT_MARGIN = 12;
constexpr int BOTTOM_MARGIN = 8;
constexpr int SCALE_WIDTH = 10;
constexpr int LABEL_GAP = 6;

} // namespace

WaterfallPlot::WaterfallPlot(ViewState& view, QWidget* parent)
    : QWidget(parent), canvas_(new WaterfallCanvas(this)) {
    setMinimumSize(320, 80);
    new PlotOverlay(
        view,
        [this, &view](QPainter& painter) {
            if (view.cursor()) {
                const int x = static_cast<int>(*view.cursor() * canvas_->width());
                painter.setPen(colors::CURSOR);
                painter.drawLine(x, 0, x, canvas_->height());
            }
        },
        canvas_);
    set_palette(Palette::thermal);
}

QRect WaterfallPlot::canvas_area() const {
    return rect().adjusted(SpectrumPlot::LEFT_MARGIN, 0, -RIGHT_MARGIN, -BOTTOM_MARGIN);
}

void WaterfallPlot::set_frame(const DisplayFrame* frame) {
    canvas_->set_frame(frame);
}

void WaterfallPlot::set_levels(const LevelRange& levels) {
    levels_ = levels;
    canvas_->set_levels(levels);
    update();
}

void WaterfallPlot::set_palette(Palette palette) {
    palette_ = render_palette(palette).transformed(QTransform().rotate(-90));
    canvas_->set_palette(palette);
    update();
}

void WaterfallPlot::resizeEvent(QResizeEvent* /*event*/) {
    canvas_->setGeometry(canvas_area());
}

void WaterfallPlot::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    const QRect area = canvas_area();
    const QRect scale(area.left() - LABEL_GAP - SCALE_WIDTH, area.top(), SCALE_WIDTH,
                      area.height());
    painter.drawImage(scale, palette_);

    painter.setPen(colors::LABEL);
    const QRect labels(0, area.top(), scale.left() - 4, area.height());
    painter.drawText(labels, Qt::AlignRight | Qt::AlignTop, QString::number(levels_.top_db));
    painter.drawText(labels, Qt::AlignRight | Qt::AlignBottom, QString::number(levels_.bottom_db));
}

} // namespace specan::ui
