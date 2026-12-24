#include "ui/plot/spectrum_plot.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/canvas/palette.hpp"
#include "ui/canvas/spectrum_canvas.hpp"
#include "ui/plot/plot_overlay.hpp"

namespace specan::ui {
namespace {

constexpr int TOP_MARGIN = 8;
constexpr int RIGHT_MARGIN = 12;
constexpr int BOTTOM_MARGIN = 24;

constexpr int LABEL_GAP = 6;
constexpr int PIXELS_PER_LEVEL_TICK = 36;
constexpr int PIXELS_PER_FREQUENCY_TICK = 100;

// Sweeps start at whole MHz.
constexpr double RANGE_RESOLUTION_HZ = 1e6;

// Readouts that change with every frame cannot be read.
constexpr qint64 PEAK_INTERVAL_MS = 250;

// Enough decimals to tell apart frequencies that are `resolution_hz` from each other.
QString frequency_label(double frequency_hz, double resolution_hz) {
    const bool is_giga = frequency_hz >= 1e9;
    const double unit = is_giga ? 1e9 : 1e6;
    const int decimals =
        std::clamp(static_cast<int>(std::ceil(std::log10(unit / resolution_hz) - 0.01)), 0, 9);
    return QString::number(frequency_hz / unit, 'f', decimals) + (is_giga ? " GHz" : " MHz");
}

QString level_label(double level_db) {
    return QString("%1 dB").arg(level_db, 0, 'f', 1);
}

} // namespace

SpectrumPlot::SpectrumPlot(ViewState& view, QWidget* parent)
    : QWidget(parent), view_(view), canvas_(new SpectrumCanvas(this)),
      overlay_(
          new PlotOverlay(view, [this](QPainter& painter) { paint_overlay(painter); }, canvas_)) {
    setMinimumSize(320, 160);
    peak_age_.start();
}

QRect SpectrumPlot::canvas_area() const {
    return rect().adjusted(LEFT_MARGIN, TOP_MARGIN, -RIGHT_MARGIN, -BOTTOM_MARGIN);
}

int SpectrumPlot::column_count() const {
    return std::max(1, static_cast<int>(std::lround(canvas_->width() * devicePixelRatioF())));
}

void SpectrumPlot::set_frame(const DisplayFrame* frame) {
    frame_ = frame;
    canvas_->set_frame(frame);
    if (frame == nullptr) {
        axis_.reset();
        axis_layout_.reset();
        peaks_.clear();
        update();
        overlay_->update();
        return;
    }

    if (axis_layout_ != frame->layout || !(axis_viewport_ == frame->viewport)) {
        axis_layout_ = frame->layout;
        axis_viewport_ = frame->viewport;
        axis_.emplace(axis_layout_, axis_viewport_);
        peaks_ = frame->peaks;
        update();
        overlay_->update();
    } else if (peak_age_.hasExpired(PEAK_INTERVAL_MS)) {
        peak_age_.restart();
        peaks_ = frame->peaks;
        overlay_->update();
    }
}

void SpectrumPlot::set_levels(const LevelRange& levels) {
    levels_ = levels;
    canvas_->set_levels(levels);
    update();
    overlay_->update();
}

void SpectrumPlot::set_peaks_visible(bool visible) {
    peaks_are_visible_ = visible;
    overlay_->update();
}

void SpectrumPlot::set_bands(std::vector<ServiceBand> bands) {
    bands_ = std::move(bands);
    band_rows_ = assign_rows(bands_);
    overlay_->update();
}

void SpectrumPlot::resizeEvent(QResizeEvent* /*event*/) {
    canvas_->setGeometry(canvas_area());
    emit resized();
}

double SpectrumPlot::y_of(double level_db) const {
    return (levels_.top_db - level_db) / (levels_.top_db - levels_.bottom_db) * canvas_->height();
}

std::vector<SpectrumPlot::LevelTick> SpectrumPlot::level_ticks() const {
    const int count = std::max(1, canvas_->height() / PIXELS_PER_LEVEL_TICK);
    const double step = tick_step(levels_.top_db - levels_.bottom_db, count);

    std::vector<LevelTick> ticks;
    for (double n = std::ceil(levels_.bottom_db / step); n * step <= levels_.top_db; ++n) {
        ticks.push_back({n * step, y_of(n * step)});
    }
    return ticks;
}

void SpectrumPlot::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setPen(colors::LABEL);
    const QRect area = canvas_area();
    const QFontMetrics metrics = painter.fontMetrics();

    for (const LevelTick& tick : level_ticks()) {
        const int y = area.top() + static_cast<int>(tick.y);
        painter.drawText(
            QRect(0, y - metrics.height() / 2, area.left() - LABEL_GAP, metrics.height()),
            Qt::AlignRight | Qt::AlignVCenter, QString::number(tick.level_db));
    }

    if (!axis_) {
        return;
    }
    const auto ticks = axis_->ticks(std::max(1, area.width() / PIXELS_PER_FREQUENCY_TICK));
    const double step = tick_step((axis_viewport_.right - axis_viewport_.left) *
                                      axis_layout_->bin_count * axis_layout_->bin_width_hz,
                                  std::max(1, area.width() / PIXELS_PER_FREQUENCY_TICK));
    int free_from = 0;
    for (const SpectrumAxis::Tick& tick : ticks) {
        const QString text =
            frequency_label(tick.frequency_hz, tick.is_range_start ? RANGE_RESOLUTION_HZ : step);
        const int text_width = metrics.horizontalAdvance(text);
        const int center = area.left() + static_cast<int>(tick.position * area.width());
        const int left = std::clamp(center - text_width / 2, 0, width() - text_width);
        if (left >= free_from) {
            painter.drawText(left, area.bottom() + LABEL_GAP + metrics.ascent(), text);
            free_from = left + text_width + 2 * LABEL_GAP;
        }
    }
}

void SpectrumPlot::paint_overlay(QPainter& painter) {
    paint_grid(painter);
    if (axis_) {
        paint_bands(painter);
    }
    if (axis_ && peaks_are_visible_) {
        paint_peaks(painter);
    }
    if (axis_ && view_.cursor()) {
        paint_cursor(painter);
    }
}

void SpectrumPlot::paint_grid(QPainter& painter) const {
    const int width = canvas_->width();
    const int height = canvas_->height();

    painter.setPen(colors::GRID);
    for (const LevelTick& tick : level_ticks()) {
        painter.drawLine(0, static_cast<int>(tick.y), width, static_cast<int>(tick.y));
    }
    if (!axis_) {
        return;
    }
    for (const SpectrumAxis::Tick& tick :
         axis_->ticks(std::max(1, width / PIXELS_PER_FREQUENCY_TICK))) {
        const int x = static_cast<int>(tick.position * width);
        painter.drawLine(x, 0, x, height);
    }
    painter.setPen(QPen(colors::LABEL, 1, Qt::DashLine));
    for (const double limit : axis_->band_limits()) {
        const int x = static_cast<int>(limit * width);
        painter.drawLine(x, 0, x, height);
    }
}

// A labeled bar for each band at the bottom, and a tint of the spectrum above it.
void SpectrumPlot::paint_bands(QPainter& painter) const {
    constexpr int PADDING = 3;
    constexpr int TINT_OPACITY = 26;
    const QFontMetrics metrics = painter.fontMetrics();
    const int row_height = metrics.height() + 1;

    for (std::size_t n = 0; n < bands_.size(); ++n) {
        const ServiceBand& band = bands_[n];
        const QString name =
            QString::fromUtf8(band.name.data(), static_cast<qsizetype>(band.name.size()));
        const QString short_name = QString(name).remove("Band ");
        const QColor color = colors::service(band.category);
        QColor tint = color;
        tint.setAlpha(TINT_OPACITY);

        for (const auto& [left, right] :
             axis_->intervals(band.start_mhz * 1e6, band.stop_mhz * 1e6)) {
            const int x = static_cast<int>(std::lround(left * canvas_->width()));
            const int width =
                std::max(2, static_cast<int>(std::lround(right * canvas_->width())) - x);
            const int y = canvas_->height() - (static_cast<int>(band_rows_[n]) + 1) * row_height;

            const QRect bar(x, y, width - 1, row_height - 1);
            painter.fillRect(QRect(x, 0, width - 1, y), tint);
            painter.fillRect(bar, color);
            for (const QString& label : {name, short_name}) {
                if (metrics.horizontalAdvance(label) + 2 * PADDING <= bar.width()) {
                    painter.setPen(Qt::white);
                    painter.drawText(bar, Qt::AlignCenter, label);
                    break;
                }
            }
        }
    }
}

void SpectrumPlot::paint_peaks(QPainter& painter) const {
    constexpr double ARROW = 5.0;
    const QFontMetrics metrics = painter.fontMetrics();
    painter.setRenderHint(QPainter::Antialiasing);

    std::vector<QRect> labels;
    for (const Peak& peak : peaks_) {
        const double x = axis_->position_of(peak.frequency_hz) * canvas_->width();
        const double y = y_of(peak.level_db) - 3.0;
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::white);
        painter.drawPolygon(QPolygonF{{x, y}, {x - ARROW, y - ARROW}, {x + ARROW, y - ARROW}});

        const QString text = frequency_label(peak.frequency_hz, axis_layout_->bin_width_hz) + "\n" +
                             level_label(peak.level_db);
        QRect box = metrics.boundingRect(QRect(0, 0, 400, 100), Qt::AlignHCenter, text);
        box.moveCenter(QPoint(static_cast<int>(x), 0));
        box.moveBottom(static_cast<int>(y - ARROW) - 2);
        box.moveLeft(std::clamp(box.left(), 0, std::max(0, canvas_->width() - box.width())));

        const bool is_free = std::ranges::none_of(
            labels, [&box](const QRect& other) { return other.intersects(box); });
        if (box.top() >= 0 && is_free) {
            painter.fillRect(box.adjusted(-2, 0, 2, 0), colors::LABEL_BACKGROUND);
            painter.setPen(Qt::white);
            painter.drawText(box, Qt::AlignHCenter, text);
            labels.push_back(box);
        }
    }
}

void SpectrumPlot::paint_cursor(QPainter& painter) const {
    const double position = *view_.cursor();
    const int x = static_cast<int>(position * canvas_->width());
    painter.setPen(colors::CURSOR);
    painter.drawLine(x, 0, x, canvas_->height());

    std::vector<std::pair<QString, QColor>> readings{
        {frequency_label(axis_->frequency_at(position), axis_layout_->bin_width_hz), Qt::white}};
    for (const ServiceBand& band : bands_) {
        if (band.contains(axis_->frequency_at(position))) {
            readings.emplace_back(
                QString::fromUtf8(band.name.data(), static_cast<qsizetype>(band.name.size())),
                colors::service(band.category).lighter(150));
        }
    }
    const auto column =
        static_cast<std::size_t>(std::clamp(position, 0.0, 1.0) * axis_viewport_.columns);
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        if (column < frame_->traces[n].size()) {
            readings.emplace_back(level_label(frame_->traces[n][column]),
                                  colors::trace(static_cast<TraceKind>(n)));
        }
    }

    constexpr int READING_GAP = 14;
    const QFontMetrics metrics = painter.fontMetrics();
    int text_width = 0;
    for (const auto& [text, color] : readings) {
        text_width += metrics.horizontalAdvance(text) + READING_GAP;
    }
    const bool fits_right = x + LABEL_GAP + text_width < canvas_->width();
    int text_x = fits_right ? x + LABEL_GAP : x - text_width;
    painter.fillRect(text_x - LABEL_GAP / 2, 0, text_width, metrics.height() + 4,
                     colors::LABEL_BACKGROUND);
    for (const auto& [text, color] : readings) {
        painter.setPen(color);
        painter.drawText(text_x, metrics.ascent() + 2, text);
        text_x += metrics.horizontalAdvance(text) + READING_GAP;
    }
}

} // namespace specan::ui
