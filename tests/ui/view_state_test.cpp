#include "ui/plot/view_state.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using specan::ui::ViewState;

TEST_CASE("zooming keeps the anchor in place", "[view]") {
    ViewState view;
    view.zoom(0.25, 0.5);
    CHECK_THAT(view.left(), WithinAbs(0.125, 1e-12));
    CHECK_THAT(view.right(), WithinAbs(0.625, 1e-12));
    CHECK_THAT(view.left() + 0.25 * (view.right() - view.left()), WithinAbs(0.25, 1e-12));
}

TEST_CASE("the view never leaves the spectrum", "[view]") {
    ViewState view;
    view.zoom(0.5, 4.0);
    CHECK_FALSE(view.is_zoomed());

    view.zoom(1.0, 0.5);
    view.pan(3.0);
    CHECK_THAT(view.right(), WithinAbs(1.0, 1e-12));
    view.pan(-9.0);
    CHECK(view.left() == 0.0);
    CHECK_THAT(view.right(), WithinAbs(0.5, 1e-12));

    view.reset();
    CHECK_FALSE(view.is_zoomed());
}

TEST_CASE("only real changes are announced", "[view]") {
    ViewState view;
    int changes = 0;
    QObject::connect(&view, &ViewState::view_changed, [&changes] { ++changes; });
    view.reset();
    view.pan(0.1);
    CHECK(changes == 0);
    view.zoom(0.5, 0.5);
    CHECK(changes == 1);
}
