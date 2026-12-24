#include "ui/theme/theme.hpp"

#include <QApplication>
#include <QComboBox>
#include <QStyleOptionComboBox>
#include <QToolBar>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstdlib>

#include "ui/theme/colors.hpp"
#include "ui/theme/control_style.hpp"

using namespace specan::ui;

namespace {

// How much of a widget has this color, or the shade of it for when the mouse is over the widget.
double share_of(QWidget& widget, const QColor& color) {
    const QImage image = widget.grab().toImage();
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            const int difference = std::max({std::abs(pixel.red() - color.red()),
                                             std::abs(pixel.green() - color.green()),
                                             std::abs(pixel.blue() - color.blue())});
            count += difference < 24 ? 1 : 0;
        }
    }
    return static_cast<double>(count) / (image.width() * image.height());
}

} // namespace

TEST_CASE("the main action stands out without being pointed at", "[theme]") {
    int argc = 0;
    const QApplication app(argc, nullptr);
    apply_theme();

    QToolBar bar;
    QWidget* button = bar.widgetForAction(bar.addAction("Run"));
    bar.show();
    QCoreApplication::processEvents();
    CHECK(share_of(*button, colors::ACCENT) == 0.0);

    button->setProperty(ControlStyle::PRIMARY, true);
    CHECK(share_of(*button, colors::ACCENT) > 0.5);

    button->setEnabled(false);
    CHECK(share_of(*button, colors::ACCENT) == 0.0);
}

TEST_CASE("a list has room for its longest entry", "[theme]") {
    int argc = 0;
    const QApplication app(argc, nullptr);
    apply_theme();

    QComboBox box;
    box.addItems({"Hann", "United States"});
    box.resize(box.sizeHint());

    QStyleOptionComboBox option;
    option.initFrom(&box);
    const QRect text = box.style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                   QStyle::SC_ComboBoxEditField, &box);
    CHECK(text.width() >= box.fontMetrics().horizontalAdvance("United States") + 2);
}

TEST_CASE("text is readable on every surface it is used on", "[theme]") {
    const auto luminance = [](const QColor& color) {
        const auto linear = [](double value) {
            return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
               0.0722 * linear(color.blueF());
    };
    const auto contrast = [&](const QColor& a, const QColor& b) {
        const auto [low, high] = std::minmax({luminance(a), luminance(b)});
        return (high + 0.05) / (low + 0.05);
    };

    for (const QColor& surface : {colors::PLOT, colors::WINDOW, colors::PANEL}) {
        CHECK(contrast(colors::TEXT, surface) >= 4.5);
        CHECK(contrast(colors::SECONDARY_TEXT, surface) >= 4.5);
        CHECK(contrast(colors::MUTED_TEXT, surface) >= 4.5);
        CHECK(contrast(colors::DATA, surface) >= 4.5);
    }
    CHECK(contrast(colors::TEXT, colors::CONTROL) >= 4.5);
    CHECK(contrast(colors::ON_ACCENT, colors::ACCENT) >= 4.5);
    CHECK(contrast(Qt::white, colors::WARNING) >= 4.5);
    for (std::size_t n = 0; n < specan::BAND_CATEGORIES; ++n) {
        CHECK(contrast(colors::TEXT, colors::service(static_cast<specan::BandCategory>(n))) >= 4.5);
    }
}
