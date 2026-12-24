#include "ui/plot/waterfall_plot.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>

#include "ui/canvas/waterfall_canvas.hpp"
#include "ui/plot/plot_overlay.hpp"
#include "ui/plot/spectrum_plot.hpp"
#include "ui/theme/colors.hpp"
#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

constexpr int BOTTOM_MARGIN = 16;
constexpr int SCALE_WIDTH = 8;
constexpr int LABEL_GAP = 8;

// Noise reaches this far above its floor. Everything below stays black.
constexpr double NOISE_HEADROOM_DB = 5.0;
constexpr double SMALLEST_SPAN_DB = 10.0;
// Signals further above the noise than this all get the brightest color.
constexpr double WIDEST_SPAN_DB = 45.0;
// The black level only moves when the noise really changes, not with every sweep.
constexpr double BLACK_TOLERANCE_DB = 2.0;

} // namespace

WaterfallPlot::WaterfallPlot(ViewState& view, QWidget* parent)
    : QWidget(parent), canvas_(new WaterfallCanvas(this)) {
    setMinimumSize(320, 80);
    new PlotOverlay(
        view,
        [this, &view](QPainter& painter) {
            if (view.cursor()) {
                const int x = static_cast<int>(*view.cursor() * canvas_->width());
                painter.setPen(colors::MUTED_TEXT);
                painter.drawLine(x, 0, x, canvas_->height());
            }
        },
        canvas_);
    set_palette(Palette::thermal);
}

QRect WaterfallPlot::canvas_area() const {
    return rect().adjusted(SpectrumPlot::LEFT_MARGIN, 0, -SpectrumPlot::RIGHT_MARGIN,
                           -BOTTOM_MARGIN);
}

void WaterfallPlot::set_frame(const DisplayFrame* frame) {
    canvas_->set_frame(frame);
    if (frame != nullptr) {
        const double black = frame->noise_floor_db + NOISE_HEADROOM_DB;
        if (std::abs(black - black_db_) > BLACK_TOLERANCE_DB) {
            black_db_ = black;
            apply_levels();
        }
    }
}

void WaterfallPlot::set_levels(const LevelRange& levels) {
    levels_ = levels;
    apply_levels();
}

void WaterfallPlot::apply_levels() {
    const double bottom =
        std::clamp(black_db_, levels_.bottom_db, levels_.top_db - SMALLEST_SPAN_DB);
    shown_levels_ = {.bottom_db = bottom,
                     .top_db = std::min(levels_.top_db, bottom + WIDEST_SPAN_DB)};
    canvas_->set_levels(shown_levels_);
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

    painter.setFont(small_figure_font());
    painter.setPen(colors::MUTED_TEXT);
    const QRect labels(0, area.top(), scale.left() - 4, area.height());
    painter.drawText(labels, Qt::AlignRight | Qt::AlignTop,
                     QString::number(std::lround(shown_levels_.top_db)));
    painter.drawText(labels, Qt::AlignRight | Qt::AlignBottom,
                     QString::number(std::lround(shown_levels_.bottom_db)));
}

} // namespace specan::ui
