#include "ui/settings.hpp"

#include <QStringList>
#include <algorithm>

#include "core/plan/sweep_plan.hpp"

namespace specan::ui {
namespace {

template <typename Enum>
Enum read_enum(const QSettings& store, const char* key, Enum fallback, Enum last) {
    bool ok = false;
    const int value = store.value(key).toInt(&ok);
    return ok && value >= 0 && value <= static_cast<int>(last) ? static_cast<Enum>(value)
                                                               : fallback;
}

double read_number(const QSettings& store, const char* key, double fallback, double low,
                   double high) {
    bool ok = false;
    const double value = store.value(key).toDouble(&ok);
    return ok && value >= low && value <= high ? value : fallback;
}

std::vector<FrequencyRange> read_ranges(const QSettings& store) {
    std::vector<FrequencyRange> ranges;
    for (const QString& text : store.value("sweep/ranges").toStringList()) {
        ranges.push_back(
            {text.section(':', 0, 0).toULongLong(), text.section(':', 1, 1).toULongLong()});
    }
    return ranges;
}

SweepConfig read_sweep(const QSettings& store) {
    const SweepConfig defaults;

    SweepConfig config;
    config.ranges = read_ranges(store);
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

Settings load_settings(const QSettings& store) {
    Settings settings;
    settings.sweep = read_sweep(store);
    settings.gain.lna_db = store.value("gain/lna_db", settings.gain.lna_db).toInt();
    settings.gain.vga_db = store.value("gain/vga_db", settings.gain.vga_db).toInt();
    settings.gain = settings.gain.supported();

    const int traces = store.value("display/traces", 1).toInt();
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        settings.traces[n] = (traces >> n & 1) != 0;
    }
    settings.average_length = static_cast<std::uint32_t>(
        read_number(store, "display/average_length", settings.average_length, 1, 10'000));
    settings.waterfall_rows_per_second = read_number(store, "display/waterfall_rows_per_second",
                                                     settings.waterfall_rows_per_second, 1, 60);
    settings.palette = read_enum(store, "display/palette", settings.palette, PALETTES.back());
    settings.show_peaks = store.value("display/show_peaks", settings.show_peaks).toBool();

    const LevelRange levels{
        .bottom_db = read_number(store, "display/bottom_db", settings.levels.bottom_db, -200, 50),
        .top_db = read_number(store, "display/top_db", settings.levels.top_db, -200, 50),
    };
    if (levels.bottom_db < levels.top_db) {
        settings.levels = levels;
    }
    return settings;
}

void save_settings(QSettings& store, const Settings& settings) {
    QStringList ranges;
    for (const FrequencyRange& range : settings.sweep.ranges) {
        ranges.append(QString("%1:%2").arg(range.start_hz).arg(range.stop_hz));
    }
    store.setValue("sweep/ranges", ranges);
    store.setValue("sweep/bin_width_hz", settings.sweep.bin_width_hz);
    store.setValue("sweep/dwell_blocks", settings.sweep.dwell_blocks);
    store.setValue("sweep/window", static_cast<int>(settings.sweep.window));
    store.setValue("sweep/detector", static_cast<int>(settings.sweep.detector));
    store.setValue("sweep/style", static_cast<int>(settings.sweep.style));
    store.setValue("sweep/reject_spurs", settings.sweep.reject_spurs);
    store.setValue("sweep/prefer_realtime", settings.sweep.prefer_realtime);

    store.setValue("gain/lna_db", settings.gain.lna_db);
    store.setValue("gain/vga_db", settings.gain.vga_db);

    int traces = 0;
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        traces |= settings.traces[n] ? 1 << n : 0;
    }
    store.setValue("display/traces", traces);
    store.setValue("display/average_length", settings.average_length);
    store.setValue("display/waterfall_rows_per_second", settings.waterfall_rows_per_second);
    store.setValue("display/palette", static_cast<int>(settings.palette));
    store.setValue("display/show_peaks", settings.show_peaks);
    store.setValue("display/bottom_db", settings.levels.bottom_db);
    store.setValue("display/top_db", settings.levels.top_db);
}

} // namespace specan::ui
