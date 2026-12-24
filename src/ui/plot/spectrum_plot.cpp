#include "ui/plot/spectrum_plot.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <utility>

#include "core/text/frequency_text.hpp"
#include "ui/canvas/spectrum_canvas.hpp"
#include "ui/plot/plot_overlay.hpp"
#include "ui/plot/plot_text.hpp"
#include "ui/theme/colors.hpp"
#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

constexpr int TOP_MARGIN = 40;
constexpr int BOTTOM_MARGIN = 24;

constexpr int LABEL_GAP = 8;
constexpr int NAME_GAP = 6;
constexpr int READING_GAP = 16;
constexpr int PIXELS_PER_LEVEL_TICK = 36;
constexpr int PIXELS_PER_FREQUENCY_TICK = 100;

// Sweeps start at whole MHz.
constexpr double RANGE_RESOLUTION_HZ = 1e6;

// Readouts that change with every frame cannot be read.
constexpr qint64 PEAK_INTERVAL_MS = 250;

// Two peaks closer than this are the same one, seen again.
constexpr double PEAK_TOLERANCE = 0.005;

QString to_text(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QString trace_name(TraceKind kind) {
    switch (kind) {
    case TraceKind::average:
        return SpectrumPlot::tr("Average");
    case TraceKind::max_hold:
        return SpectrumPlot::tr("Max");
    case TraceKind::min_hold:
        return SpectrumPlot::tr("Min");
    case TraceKind::live:
        break;
    }
    return SpectrumPlot::tr("Live");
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
        peaks_.clear();
        candidates_ = frame->peaks;
        update();
        overlay_->update();
    } else if (peak_age_.hasExpired(PEAK_INTERVAL_MS)) {
        peak_age_.restart();
        keep_lasting_peaks(frame->peaks);
        overlay_->update();
    }
}

// Only labels what was there before as well, so that no label is left behind by a burst.
void SpectrumPlot::keep_lasting_peaks(const std::vector<Peak>& peaks) {
    const std::vector<Peak> previous = std::exchange(candidates_, peaks);
    peaks_ = peaks;
    std::erase_if(peaks_, [&](const Peak& peak) {
        const double position = axis_->position_of(peak.frequency_hz);
        return std::ranges::none_of(previous, [&](const Peak& other) {
            return std::abs(axis_->position_of(other.frequency_hz) - position) < PEAK_TOLERANCE;
        });
    });
}

void SpectrumPlot::set_sweep_time(const QString& text) {
    sweep_time_ = text;
    update();
}

void SpectrumPlot::set_warning(const QString& text) {
    if (text != warning_) {
        warning_ = text;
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
    paint_axes(painter);
    if (axis_) {
        paint_settings(painter);
    }
}

void SpectrumPlot::paint_axes(QPainter& painter) const {
    const QRect area = canvas_area();
    painter.setFont(small_figure_font());
    painter.setPen(colors::MUTED_TEXT);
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
    const int count = std::max(1, area.width() / PIXELS_PER_FREQUENCY_TICK);
    const double step = tick_step(visible_span_hz(), count);
    int free_from = 0;
    for (const SpectrumAxis::Tick& tick : axis_->ticks(count)) {
        const QString text =
            frequency_text(tick.frequency_hz, tick.is_range_start ? RANGE_RESOLUTION_HZ : step);
        const int text_width = metrics.horizontalAdvance(text);
        const int center = area.left() + static_cast<int>(tick.position * area.width());
        const int left = std::clamp(center - text_width / 2, 0, width() - text_width);
        if (left >= free_from) {
            painter.drawText(left, area.bottom() + LABEL_GAP + metrics.ascent(), text);
            free_from = left + text_width + 2 * LABEL_GAP;
        }
    }
}

// What the picture was measured with, along its upper edge as on a bench instrument.
void SpectrumPlot::paint_settings(QPainter& painter) const {
    constexpr int ITEM_GAP = 24;
    const double span_hz = visible_span_hz();
    const auto range_count = axis_->band_limits().size() + 1;

    std::vector<std::pair<QString, QString>> left;
    if (range_count == 1) {
        left.emplace_back(tr("Center"), frequency_text(axis_->frequency_at(0.5), span_hz / 1000));
    } else {
        left.emplace_back(tr("Ranges"), QString::number(range_count));
    }
    left.emplace_back(tr("Span"), QString::fromStdString(format_frequency(span_hz)));

    std::vector<std::pair<QString, QString>> right{
        {tr("Resolution"), QString::fromStdString(format_frequency(axis_layout_->bin_width_hz))}};
    if (!sweep_time_.isEmpty()) {
        right.emplace_back(tr("Sweep"), sweep_time_);
    }

    const QFont name_font = font();
    const QFont value_font = figure_font();
    const QFontMetrics name_metrics(name_font);
    const QFontMetrics value_metrics(value_font);
    const int baseline = (TOP_MARGIN + value_metrics.capHeight()) / 2;

    const auto draw = [&](const std::vector<std::pair<QString, QString>>& items, int x) {
        for (const auto& [name, value] : items) {
            painter.setFont(name_font);
            painter.setPen(colors::MUTED_TEXT);
            painter.drawText(x, baseline, name);
            x += name_metrics.horizontalAdvance(name) + LABEL_GAP;
            painter.setFont(value_font);
            painter.setPen(colors::TEXT);
            painter.drawText(x, baseline, value);
            x += value_metrics.horizontalAdvance(value) + ITEM_GAP;
        }
        return x - ITEM_GAP;
    };

    const QRect area = canvas_area();
    int right_width = -ITEM_GAP;
    for (const auto& [name, value] : right) {
        right_width += name_metrics.horizontalAdvance(name) + LABEL_GAP +
                       value_metrics.horizontalAdvance(value) + ITEM_GAP;
    }
    const int left_end = draw(left, area.left());
    const int right_start = area.right() - right_width;
    if (right_start > left_end + ITEM_GAP) {
        draw(right, right_start);
    }
}

double SpectrumPlot::visible_span_hz() const {
    return (axis_viewport_.right - axis_viewport_.left) * axis_layout_->bin_count *
           axis_layout_->bin_width_hz;
}

void SpectrumPlot::paint_overlay(QPainter& painter) {
    paint_grid(painter);
    if (axis_) {
        paint_bands(painter);
    }
    // Peak labels keep clear of what is drawn on top of them.
    std::vector<QRect> occupied;
    if (!warning_.isEmpty()) {
        occupied.push_back(warning_box());
    }
    if (axis_ && view_.cursor()) {
        occupied.push_back(cursor_box(read_cursor()));
    }
    if (axis_ && peaks_are_visible_) {
        paint_peaks(painter, occupied);
    }
    if (axis_ && view_.cursor()) {
        paint_cursor(painter);
    }
    if (!warning_.isEmpty()) {
        paint_warning(painter);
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
    painter.setPen(QPen(colors::MUTED_TEXT, 1, Qt::DashLine));
    for (const double limit : axis_->band_limits()) {
        const int x = static_cast<int>(limit * width);
        painter.drawLine(x, 0, x, height);
    }
}

// A labeled bar for each band at the bottom, and a tint of the spectrum above it.
void SpectrumPlot::paint_bands(QPainter& painter) const {
    constexpr int PADDING = 4;
    constexpr int TINT_OPACITY = 30;
    painter.setFont(font());
    const QFontMetrics metrics = painter.fontMetrics();
    const int row_height = metrics.height() + 1;

    for (std::size_t n = 0; n < bands_.size(); ++n) {
        const ServiceBand& band = bands_[n];
        const QString name = to_text(band.name);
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
                    painter.setPen(colors::TEXT);
                    painter.drawText(bar, Qt::AlignCenter, label);
                    break;
                }
            }
        }
    }
}

void SpectrumPlot::paint_peaks(QPainter& painter, std::vector<QRect> occupied) const {
    constexpr double ARROW = 4.0;
    painter.setFont(small_figure_font());
    painter.setRenderHint(QPainter::Antialiasing);
    const QFontMetrics metrics = painter.fontMetrics();

    for (const Peak& peak : peaks_) {
        const double x = axis_->position_of(peak.frequency_hz) * canvas_->width();
        const double y = y_of(peak.level_db) - 4.0;

        const QString text = frequency_text(peak.frequency_hz, axis_layout_->bin_width_hz) + "\n" +
                             level_text(peak.level_db);
        QRect box = metrics.boundingRect(QRect(0, 0, 400, 100), Qt::AlignHCenter, text);
        box.moveCenter(QPoint(static_cast<int>(x), 0));
        box.moveBottom(static_cast<int>(y - ARROW) - 4);
        if (box.top() < 0) {
            const bool fits_right = x + LABEL_GAP + box.width() < canvas_->width();
            box.moveTop(std::max(static_cast<int>(y) - box.height() / 2, 2));
            box.moveLeft(
                static_cast<int>(fits_right ? x + LABEL_GAP : x - LABEL_GAP - box.width()));
        }
        box.moveLeft(std::clamp(box.left(), 0, std::max(0, canvas_->width() - box.width())));

        // The strongest peaks come first. The others give way instead of crowding them.
        const QRect clearance = box.adjusted(-LABEL_GAP, -4, LABEL_GAP, 4);
        const bool is_free = std::ranges::none_of(
            occupied, [&clearance](const QRect& other) { return other.intersects(clearance); });
        if (!is_free || y < 0) {
            continue;
        }
        occupied.push_back(box);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors::TEXT);
        painter.drawPolygon(QPolygonF{{x, y}, {x - ARROW, y - ARROW}, {x + ARROW, y - ARROW}});
        painter.setPen(colors::TEXT);
        painter.drawText(box, Qt::AlignHCenter, text);
    }
}

std::vector<SpectrumPlot::Reading> SpectrumPlot::read_cursor() const {
    const double position = *view_.cursor();
    const double frequency = axis_->frequency_at(position);
    const auto column =
        static_cast<std::size_t>(std::clamp(position, 0.0, 1.0) * axis_viewport_.columns);

    std::vector<Reading> readings{
        {{}, frequency_text(frequency, axis_layout_->bin_width_hz), colors::TEXT}};
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        const auto kind = static_cast<TraceKind>(n);
        if (column < frame_->traces[n].size()) {
            readings.push_back({trace_name(kind), level_text(frame_->traces[n][column]),
                                kind == TraceKind::live ? colors::DATA : colors::TEXT});
        }
    }
    for (const ServiceBand& band : bands_) {
        if (band.contains(frequency)) {
            readings.push_back({to_text(band.name), {}, colors::TEXT});
        }
    }
    return readings;
}

int SpectrumPlot::width_of(const Reading& reading) const {
    const int name = QFontMetrics(font()).horizontalAdvance(reading.name);
    const int value = QFontMetrics(figure_font()).horizontalAdvance(reading.value);
    return name + value + (name > 0 && value > 0 ? NAME_GAP : 0);
}

QRect SpectrumPlot::cursor_box(const std::vector<Reading>& readings) const {
    int width = READING_GAP * static_cast<int>(readings.size() - 1) + 2 * LABEL_GAP;
    for (const Reading& reading : readings) {
        width += width_of(reading);
    }
    const int x = static_cast<int>(*view_.cursor() * canvas_->width());
    const bool fits_right = x + LABEL_GAP + width < canvas_->width();
    return {fits_right ? x + LABEL_GAP : x - LABEL_GAP - width, LABEL_GAP, width,
            QFontMetrics(figure_font()).height() + LABEL_GAP};
}

void SpectrumPlot::paint_cursor(QPainter& painter) const {
    const std::vector<Reading> readings = read_cursor();
    const QRect box = cursor_box(readings);
    const int x = static_cast<int>(*view_.cursor() * canvas_->width());

    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setPen(colors::MUTED_TEXT);
    painter.drawLine(x, 0, x, canvas_->height());
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(colors::HAIRLINE);
    painter.setBrush(colors::PANEL);
    painter.drawRoundedRect(box, 6, 6);

    int left = box.left() + LABEL_GAP;
    const int baseline = box.top() + (box.height() + QFontMetrics(figure_font()).capHeight()) / 2;
    for (const Reading& reading : readings) {
        int value_left = left;
        if (!reading.name.isEmpty()) {
            painter.setFont(font());
            painter.setPen(colors::SECONDARY_TEXT);
            painter.drawText(left, baseline, reading.name);
            value_left += painter.fontMetrics().horizontalAdvance(reading.name) + NAME_GAP;
        }
        painter.setFont(figure_font());
        painter.setPen(reading.color);
        painter.drawText(value_left, baseline, reading.value);
        left += width_of(reading) + READING_GAP;
    }
}

QRect SpectrumPlot::warning_box() const {
    const QFontMetrics metrics(heading_font());
    const int width = metrics.horizontalAdvance(warning_) + 2 * LABEL_GAP;
    return {canvas_->width() - LABEL_GAP - width, LABEL_GAP, width, metrics.height() + LABEL_GAP};
}

void SpectrumPlot::paint_warning(QPainter& painter) const {
    const QRect box = warning_box();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors::WARNING);
    painter.drawRoundedRect(box, 6, 6);
    painter.setFont(heading_font());
    painter.setPen(Qt::white);
    painter.drawText(box, Qt::AlignCenter, warning_);
}

} // namespace specan::ui
