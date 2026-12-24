#pragma once

#include <QElapsedTimer>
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
    static constexpr int LEFT_MARGIN = 52;

    explicit SpectrumPlot(ViewState& view, QWidget* parent = nullptr);

    // The frame has to stay valid until the next call. Null shows nothing.
    void set_frame(const DisplayFrame* frame);
    void set_levels(const LevelRange& levels);
    void set_peaks_visible(bool visible);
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

    [[nodiscard]] QRect canvas_area() const;
    [[nodiscard]] std::vector<LevelTick> level_ticks() const;
    [[nodiscard]] double y_of(double level_db) const;

    void paint_overlay(QPainter& painter);
    void paint_grid(QPainter& painter) const;
    void paint_bands(QPainter& painter) const;
    void paint_peaks(QPainter& painter) const;
    void paint_cursor(QPainter& painter) const;

    ViewState& view_;
    SpectrumCanvas* canvas_;
    PlotOverlay* overlay_;

    const DisplayFrame* frame_ = nullptr;
    std::optional<SpectrumAxis> axis_;
    std::shared_ptr<const SpectrumLayout> axis_layout_;
    Viewport axis_viewport_;
    LevelRange levels_;

    std::vector<ServiceBand> bands_;
    std::vector<std::size_t> band_rows_;

    bool peaks_are_visible_ = true;
    std::vector<Peak> peaks_;
    QElapsedTimer peak_age_;
};

} // namespace specan::ui
