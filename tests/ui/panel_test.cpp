#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QSlider>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>

#include "specan/ui/panels/gain_slider.hpp"
#include "ui/gain_panel.hpp"
#include "ui/sweep_panel.hpp"

using namespace specan;
using namespace specan::ui;

TEST_CASE("without a radio, only spur rejection can be changed", "[panels]") {
    int argc = 0;
    const QApplication app(argc, nullptr);

    SweepPanel panel{SweepConfig{}};
    SweepConfig config;
    QObject::connect(&panel, &SweepPanel::config_changed,
                     [&config](const SweepConfig& changed) { config = changed; });
    panel.set_radio_available(false);
    for (const auto* list : panel.findChildren<QComboBox*>()) {
        CHECK_FALSE(list->isEnabled());
    }

    for (auto* box : panel.findChildren<QCheckBox*>()) {
        box->click();
    }
    CHECK(config.reject_spurs);
    CHECK(config.prefer_realtime);
}

TEST_CASE("chosen ranges become part of the configuration", "[panels]") {
    int argc = 0;
    const QApplication app(argc, nullptr);

    SweepPanel panel{SweepConfig{}};
    SweepConfig config;
    QObject::connect(&panel, &SweepPanel::config_changed,
                     [&config](const SweepConfig& changed) { config = changed; });
    const std::vector<FrequencyRange> ranges{{100'000'000, 120'000'000}};
    panel.set_ranges(ranges);
    CHECK(config.ranges == ranges);
}

TEST_CASE("the gain panel shows what the stages add up to", "[panels]") {
    int argc = 0;
    const QApplication app(argc, nullptr);

    GainPanel panel{GainSettings{.lna_db = 0, .vga_db = 0}};
    GainSettings gain;
    QObject::connect(&panel, &GainPanel::gain_changed,
                     [&gain](const GainSettings& changed) { gain = changed; });
    for (auto* slider : panel.findChildren<QSlider*>()) {
        slider->setValue(slider->maximum());
    }
    CHECK(gain.lna_db == GainSettings::LNA_MAX_DB);
    CHECK(gain.vga_db == GainSettings::VGA_MAX_DB);

    const auto labels = panel.findChildren<QLabel*>();
    CHECK(std::ranges::any_of(labels, [&gain](const QLabel* label) {
        return label->text() == gain_text(gain.total_db());
    }));
}
