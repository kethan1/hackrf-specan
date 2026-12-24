#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QRect>
#include <QString>
#include <QWidget>
#include <optional>
#include <vector>

#include "core/bandplan/band_plan.hpp"
#include "display/display_pipeline.hpp"
#include "display/spectrum_axis.hpp"
#include "ui/canvas/level_range.hpp"
#include "ui/plot/view_state.hpp"

namespace specan::ui {

class PlotOverlay;
class SpectrumCanvas;

// The traces with their level and frequency axes.
class SpectrumPlot final : public QWidget {
    Q_OBJECT

  public:
    static constexpr int LEFT_MARGIN = 56;
    static constexpr int RIGHT_MARGIN = 16;

    explicit SpectrumPlot(ViewState& view, QWidget* parent = nullptr);

    // The frame has to stay valid until the next call. Null shows nothing.
    void set_frame(const DisplayFrame* frame);
    void set_levels(const LevelRange& levels);
    void set_peaks_visible(bool visible);
    // Shown next to the other settings. Nothing is shown if it is empty.
    void set_sweep_time(const QString& text);
    // Shown in the plot until it is empty again.
    void set_warning(const QString& text);
    // Marks these bands, which have to be sorted by frequency.
    void set_bands(std::vector<ServiceBand> bands);

    [[nodiscard]] int column_count() const;

  signals:
    void resized();

  protected:
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    struct LevelTick {
        double level_db;
        double y;
    };

    // One value under the cursor. Either part may be missing.
    struct Reading {
        QString name;
        QString value;
        QColor color;
    };

    [[nodiscard]] QRect canvas_area() const;
    [[nodiscard]] std::vector<LevelTick> level_ticks() const;
    [[nodiscard]] double y_of(double level_db) const;

    [[nodiscard]] double visible_span_hz() const;
    void keep_lasting_peaks(const std::vector<Peak>& peaks);

    void paint_axes(QPainter& painter) const;
    void paint_settings(QPainter& painter) const;
    void paint_overlay(QPainter& painter);
    void paint_grid(QPainter& painter) const;
    void paint_bands(QPainter& painter) const;
    void paint_peaks(QPainter& painter, std::vector<QRect> occupied) const;

    [[nodiscard]] std::vector<Reading> read_cursor() const;
    [[nodiscard]] int width_of(const Reading& reading) const;
    [[nodiscard]] QRect cursor_box(const std::vector<Reading>& readings) const;
    void paint_cursor(QPainter& painter) const;
    [[nodiscard]] QRect warning_box() const;
    void paint_warning(QPainter& painter) const;

    ViewState& view_;
    SpectrumCanvas* canvas_;
    PlotOverlay* overlay_;

    const DisplayFrame* frame_ = nullptr;
    std::optional<SpectrumAxis> axis_;
    std::shared_ptr<const SpectrumLayout> axis_layout_;
    Viewport axis_viewport_;
    LevelRange levels_;
    QString sweep_time_;
    QString warning_;

    std::vector<ServiceBand> bands_;
    std::vector<std::size_t> band_rows_;

    bool peaks_are_visible_ = true;
    std::vector<Peak> peaks_;
    std::vector<Peak> candidates_;
    QElapsedTimer peak_age_;
};

} // namespace specan::ui
