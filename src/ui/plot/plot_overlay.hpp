#pragma once

#include <QWidget>
#include <functional>
#include <optional>

#include "ui/plot/view_state.hpp"

namespace specan::ui {

// A transparent layer on top of a canvas. It draws what QPainter is good at, and turns the mouse
// into zooming, panning and a cursor.
class PlotOverlay final : public QWidget {
    Q_OBJECT

  public:
    using Painter = std::function<void(QPainter&)>;

    PlotOverlay(ViewState& view, Painter painter, QWidget* canvas);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

  private:
    ViewState& view_;
    Painter painter_;
    std::optional<double> drag_x_;
};

} // namespace specan::ui
