#pragma once

#include <QSettings>

#include "core/bandplan/band_plan.hpp"
#include "core/plan/sweep_config.hpp"
#include "device/gain_settings.hpp"
#include "display/display_pipeline.hpp"
#include "ui/canvas/level_range.hpp"
#include "ui/canvas/palette.hpp"

namespace specan::ui {

struct Settings {
    SweepConfig sweep;
    GainSettings gain;
    TraceSelection traces{true};
    std::uint32_t average_length = 16;
    double waterfall_rows_per_second = 30.0;
    LevelRange levels;
    Palette palette = Palette::thermal;
    bool show_peaks = true;
    Region region = Region::united_states;
    BandSelection bands{};

    friend bool operator==(const Settings&, const Settings&) = default;
};

// Values that are missing or that no longer make sense fall back to their defaults. The amplifier
// and the antenna power always start switched off, since they can damage what is connected.
[[nodiscard]] Settings load_settings(const QSettings& store);
void save_settings(QSettings& store, const Settings& settings);

} // namespace specan::ui
