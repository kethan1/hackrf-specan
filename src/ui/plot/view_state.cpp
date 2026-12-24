#include "ui/plot/view_state.hpp"

#include <algorithm>

namespace specan::ui {
namespace {

constexpr double NARROWEST_VIEW = 1e-5;

} // namespace

void ViewState::zoom(double anchor, double factor) {
    const double width = std::clamp((right_ - left_) * factor, NARROWEST_VIEW, 1.0);
    show(left_ + anchor * (right_ - left_ - width), width);
}

void ViewState::pan(double distance) {
    const double width = right_ - left_;
    show(left_ + distance * width, width);
}

void ViewState::reset() {
    show(0.0, 1.0);
}

void ViewState::set_cursor(std::optional<double> position) {
    if (position != cursor_) {
        cursor_ = position;
        emit cursor_changed();
    }
}

void ViewState::show(double left, double width) {
    left = std::clamp(left, 0.0, 1.0 - width);
    if (left != left_ || left + width != right_) {
        left_ = left;
        right_ = left + width;
        emit view_changed();
    }
}

} // namespace specan::ui
