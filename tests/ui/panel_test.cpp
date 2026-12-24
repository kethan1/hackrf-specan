#include <QApplication>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QPushButton>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>

#include "ui/panels/band_panel.hpp"
#include "ui/panels/frequency_edit.hpp"
#include "ui/panels/sweep_panel.hpp"

using namespace specan;
using namespace specan::ui;

namespace {

std::ptrdiff_t visible_fields(const QWidget& panel) {
    return std::ranges::count_if(panel.findChildren<FrequencyEdit*>(), [](const QWidget* field) {
        return field->visibleRegion().boundingRect().height() == field->height();
    });
}

// New rows are laid out while events are processed.
bool shows_fields(const QWidget& panel, std::ptrdiff_t count) {
    QElapsedTimer timer;
    timer.start();
    while (visible_fields(panel) != count && timer.elapsed() < 2000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return visible_fields(panel) == count;
}

} // namespace

TEST_CASE("the ranges of a sweep can be seen, however many there are", "[panels]") {
    int argc = 0;
    const QApplication app(argc, nullptr);

    SweepPanel panel{SweepConfig{}};
    panel.show();
    CHECK(shows_fields(panel, 2));

    std::vector<FrequencyRange> ranges;
    for (std::uint64_t n = 1; n <= 3; ++n) {
        ranges.push_back({n * 100'000'000, n * 100'000'000 + 20'000'000});
    }
    panel.set_ranges(ranges);
    CHECK(shows_fields(panel, 6));

    for (std::uint64_t n = 4; n <= 13; ++n) {
        ranges.push_back({n * 100'000'000, n * 100'000'000 + 20'000'000});
    }
    panel.set_ranges(ranges);
    CHECK(shows_fields(panel, 10));
}

TEST_CASE("only the checked bands are scanned", "[panels]") {
    int argc = 0;
    const QApplication app(argc, nullptr);

    BandPanel panel(Region::united_states, {});
    std::vector<FrequencyRange> scanned;
    QObject::connect(&panel, &BandPanel::scan_requested,
                     [&scanned](const std::vector<FrequencyRange>& ranges) { scanned = ranges; });

    auto* scan = panel.findChild<QPushButton*>();
    CHECK_FALSE(scan->isEnabled());
    panel.findChildren<QCheckBox*>().front()->click();
    REQUIRE(scan->isEnabled());
    scan->click();

    BandSelection cellular{};
    cellular[static_cast<std::size_t>(BandCategory::cellular_downlink)] = true;
    CHECK(panel.selection() == cellular);
    CHECK(scanned == to_ranges(find_bands(Region::united_states, cellular)));

    panel.set_radio_available(false);
    CHECK_FALSE(scan->isEnabled());
}
