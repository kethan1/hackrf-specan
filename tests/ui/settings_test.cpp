#include "ui/settings.hpp"

#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

using namespace specan;
using namespace specan::ui;

namespace {

class SettingsFile {
  public:
    SettingsFile() : store(directory_.filePath("settings.ini"), QSettings::IniFormat) {}

  private:
    QTemporaryDir directory_;

  public:
    QSettings store;
};

} // namespace

TEST_CASE("settings survive being saved", "[settings]") {
    Settings settings;
    settings.sweep.ranges = {{88'000'000, 108'000'000}, {2'400'000'000, 2'500'000'000}};
    settings.sweep.bin_width_hz = 2'500;
    settings.sweep.window = WindowType::flat_top;
    settings.sweep.style = SweepStyle::fast;
    settings.gain = {.lna_db = 16, .vga_db = 30};
    settings.traces = {false, true, true, false};
    settings.levels = {.bottom_db = -95, .top_db = -20};
    settings.palette = Palette::viridis;
    settings.region = Region::europe;
    settings.bands = {true, false, true};

    SettingsFile file;
    save_settings(file.store, settings);
    CHECK(load_settings(file.store) == settings);
}

TEST_CASE("missing and broken settings fall back to defaults", "[settings]") {
    SettingsFile file;
    CHECK(load_settings(file.store) == Settings{});

    file.store.setValue("sweep/ranges", QStringList{"500:100"});
    file.store.setValue("sweep/window", 99);
    file.store.setValue("gain/lna_db", 1000);
    file.store.setValue("display/top_db", "loud");
    file.store.setValue("display/bottom_db", 40);

    const Settings settings = load_settings(file.store);
    CHECK(settings.sweep == SweepConfig{});
    CHECK(settings.gain.lna_db == GainSettings::LNA_MAX_DB);
    CHECK(settings.levels == LevelRange{});
}

TEST_CASE("nothing that can cause damage is switched on at the start", "[settings]") {
    Settings settings;
    settings.gain.amp = true;
    settings.gain.antenna_power = true;

    SettingsFile file;
    save_settings(file.store, settings);
    CHECK_FALSE(load_settings(file.store).gain.amp);
    CHECK_FALSE(load_settings(file.store).gain.antenna_power);
}
