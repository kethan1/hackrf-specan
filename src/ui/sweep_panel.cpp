#include "ui/sweep_panel.hpp"

#include <QCheckBox>
#include <array>

#include "core/plan/radio_timing.hpp"
#include "specan/ui/panels/choice.hpp"

namespace specan::ui {
namespace {

constexpr FrequencyRange FULL_RANGE{1'000'000, 6'000'000'000};
constexpr std::array<std::uint32_t, 6> DWELLS{1, 2, 4, 8, 16, 32};

Choices<std::uint32_t> dwell_choices() {
    Choices<std::uint32_t> choices;
    for (const std::uint32_t blocks : DWELLS) {
        const double milliseconds = blocks * 1e3 * radio::BLOCK_SAMPLES / radio::SAMPLE_RATE_HZ;
        choices.emplace_back(QObject::tr("%1 ms").arg(milliseconds, 0, 'g', 2), blocks);
    }
    return choices;
}

} // namespace

SweepPanel::SweepPanel(const SweepConfig& config, QWidget* parent)
    : RangePanel(config.ranges, FULL_RANGE, parent), config_(config) {
    const auto notify = [this] { emit config_changed(config_); };

    auto* bin_width = make_bin_width_choice(config_.bin_width_hz, notify);
    auto* dwell = make_choice(dwell_choices(), config_.dwell_blocks, notify);
    auto* window = make_window_choice(config_.window, notify);
    auto* detector = make_detector_choice(config_.detector, notify);
    auto* style = make_choice<SweepStyle>(
        {{tr("Clean"), SweepStyle::clean}, {tr("Fast, 1.5×"), SweepStyle::fast}}, config_.style,
        notify);
    style->setToolTip(tr("Fast uses the center of each tuning too, where the noise is slightly "
                         "higher. That is a narrow spot every 15 MHz."));
    add_row(tr("Bin width"), bin_width);
    add_row(tr("Dwell"), dwell);
    add_row(tr("Window"), window);
    add_row(tr("Detector"), detector);
    add_row(tr("Sweep"), style);

    auto* reject_spurs = new QCheckBox(tr("Reject spurs"));
    reject_spurs->setToolTip(
        tr("Removes carriers that the HackRF produces by itself. Real transmissions that are both "
           "very short and very narrow can disappear too. Recordings that were made without it "
           "only lose the harmonics of the clock."));
    reject_spurs->setChecked(config_.reject_spurs);
    connect(reject_spurs, &QCheckBox::toggled, this, [this, notify](bool checked) {
        config_.reject_spurs = checked;
        notify();
    });

    auto* realtime = new QCheckBox(tr("Real time"));
    realtime->setToolTip(tr("Receives a single range of up to 15 MHz without gaps instead of "
                            "sweeping it."));
    realtime->setChecked(config_.prefer_realtime);
    connect(realtime, &QCheckBox::toggled, this, [this, notify](bool checked) {
        config_.prefer_realtime = checked;
        notify();
    });
    add_row(reject_spurs, realtime);
    add_error_row();

    require_radio({bin_width, dwell, window, detector, style, realtime});
    connect(this, &RangePanel::ranges_changed, this, [this, notify] {
        config_.ranges = ranges();
        notify();
    });
}

} // namespace specan::ui
