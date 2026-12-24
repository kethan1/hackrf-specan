#pragma once

#include <QWidget>

#include "display/display_pipeline.hpp"
#include "ui/canvas/level_range.hpp"
#include "ui/canvas/palette.hpp"
#include "ui/plot/view_state.hpp"

namespace specan::ui {

class WaterfallCanvas;

// The history of the spectrum, with its columns below those of the SpectrumPlot.
class WaterfallPlot final : public QWidget {
    Q_OBJECT

  public:
    explicit WaterfallPlot(ViewState& view, QWidget* parent = nullptr);

    // The frame has to stay valid until the next call. Null shows nothing.
    void set_frame(const DisplayFrame* frame);
    void set_levels(const LevelRange& levels);
    void set_palette(Palette palette);

  protected:
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    [[nodiscard]] QRect canvas_area() const;
    void apply_levels();

    WaterfallCanvas* canvas_;
    LevelRange levels_;
    // The darkest color starts at the noise, so that only signals light up.
    double black_db_ = -200.0;
    LevelRange shown_levels_;
    QImage palette_;
};

} // namespace specan::ui
