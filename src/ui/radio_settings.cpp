#include "ui/radio_settings.hpp"

#include "core/plan/sweep_plan.hpp"
#include "specan/ui/settings_store.hpp"

namespace specan::ui {
namespace {

SweepConfig read_sweep(const QSettings& store) {
    const SweepConfig defaults;

    SweepConfig config;
    config.ranges = read_ranges(store, "sweep/ranges");
    config.bin_width_hz = read_number(store, "sweep/bin_width_hz", defaults.bin_width_hz, 1.0, 1e7);
    config.dwell_blocks = static_cast<std::uint32_t>(
        read_number(store, "sweep/dwell_blocks", defaults.dwell_blocks, 1, 1024));
    config.window = read_enum(store, "sweep/window", defaults.window, WindowType::flat_top);
    config.detector = read_enum(store, "sweep/detector", defaults.detector, Detector::peak);
    config.style = read_enum(store, "sweep/style", defaults.style, SweepStyle::fast);
    config.reject_spurs = store.value("sweep/reject_spurs", defaults.reject_spurs).toBool();
    config.prefer_realtime =
        store.value("sweep/prefer_realtime", defaults.prefer_realtime).toBool();

    try {
        static_cast<void>(make_sweep_plan(config));
        return config;
    } catch (const PlanError&) {
        return defaults;
    }
}

} // namespace

RadioSettings load_radio_settings(const QSettings& store) {
    RadioSettings settings;
    settings.sweep = read_sweep(store);
    settings.gain.lna_db = store.value("gain/lna_db", settings.gain.lna_db).toInt();
    settings.gain.vga_db = store.value("gain/vga_db", settings.gain.vga_db).toInt();
    settings.gain = settings.gain.supported();
    return settings;
}

void save_radio_settings(QSettings& store, const RadioSettings& settings) {
    save_ranges(store, "sweep/ranges", settings.sweep.ranges);
    store.setValue("sweep/bin_width_hz", settings.sweep.bin_width_hz);
    store.setValue("sweep/dwell_blocks", settings.sweep.dwell_blocks);
    store.setValue("sweep/window", static_cast<int>(settings.sweep.window));
    store.setValue("sweep/detector", static_cast<int>(settings.sweep.detector));
    store.setValue("sweep/style", static_cast<int>(settings.sweep.style));
    store.setValue("sweep/reject_spurs", settings.sweep.reject_spurs);
    store.setValue("sweep/prefer_realtime", settings.sweep.prefer_realtime);

    store.setValue("gain/lna_db", settings.gain.lna_db);
    store.setValue("gain/vga_db", settings.gain.vga_db);
}

} // namespace specan::ui
