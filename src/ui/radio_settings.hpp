#pragma once

#include <QSettings>

#include "core/plan/sweep_config.hpp"
#include "device/gain_settings.hpp"

namespace specan::ui {

struct RadioSettings {
    SweepConfig sweep;
    GainSettings gain;

    friend bool operator==(const RadioSettings&, const RadioSettings&) = default;
};

// Values that are missing or that no longer make sense fall back to their defaults. The amplifier
// and the antenna power always start switched off, since they can damage what is connected.
[[nodiscard]] RadioSettings load_radio_settings(const QSettings& store);
void save_radio_settings(QSettings& store, const RadioSettings& settings);

} // namespace specan::ui
