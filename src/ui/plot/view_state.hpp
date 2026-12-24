#pragma once

#include <QObject>
#include <optional>

namespace specan::ui {

// The zoom and the cursor that all plots share. Positions are fractions of the visible width.
class ViewState final : public QObject {
    Q_OBJECT

  public:
    using QObject::QObject;

    // The visible part as fractions of the whole spectrum.
    [[nodiscard]] double left() const noexcept {
        return left_;
    }
    [[nodiscard]] double right() const noexcept {
        return right_;
    }
    [[nodiscard]] bool is_zoomed() const noexcept {
        return right_ - left_ < 1.0;
    }
    [[nodiscard]] std::optional<double> cursor() const noexcept {
        return cursor_;
    }

    // Scales the visible width and keeps what is at `anchor` in place.
    void zoom(double anchor, double factor);
    void pan(double distance);
    void reset();
    void set_cursor(std::optional<double> position);

  signals:
    void view_changed();
    void cursor_changed();

  private:
    void show(double left, double width);

    double left_ = 0.0;
    double right_ = 1.0;
    std::optional<double> cursor_;
};

} // namespace specan::ui
