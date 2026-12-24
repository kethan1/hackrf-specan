#include "ui/plot/plot_overlay.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <cmath>
#include <utility>

namespace specan::ui {
namespace {

constexpr double ZOOM_PER_WHEEL_STEP = 0.8;
constexpr double WHEEL_STEP = 120.0;

} // namespace

PlotOverlay::PlotOverlay(ViewState& view, Painter painter, QWidget* canvas)
    : QWidget(canvas), view_(view), painter_(std::move(painter)) {
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    canvas->installEventFilter(this);
    connect(&view_, &ViewState::cursor_changed, this, qOverload<>(&QWidget::update));
}

bool PlotOverlay::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Resize) {
        resize(static_cast<QResizeEvent*>(event)->size());
    }
    return QWidget::eventFilter(watched, event);
}

void PlotOverlay::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter_(painter);
}

void PlotOverlay::wheelEvent(QWheelEvent* event) {
    const double steps = event->angleDelta().y() / WHEEL_STEP;
    view_.zoom(event->position().x() / width(), std::pow(ZOOM_PER_WHEEL_STEP, steps));
    event->accept();
}

void PlotOverlay::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        drag_x_ = event->position().x();
        setCursor(Qt::ClosedHandCursor);
    }
}

void PlotOverlay::mouseMoveEvent(QMouseEvent* event) {
    const double x = event->position().x();
    if (drag_x_) {
        view_.pan((*drag_x_ - x) / width());
        drag_x_ = x;
    }
    view_.set_cursor(x / width());
}

void PlotOverlay::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        drag_x_.reset();
        setCursor(Qt::CrossCursor);
    }
}

void PlotOverlay::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        view_.reset();
    }
}

void PlotOverlay::leaveEvent(QEvent* /*event*/) {
    view_.set_cursor(std::nullopt);
}

} // namespace specan::ui
