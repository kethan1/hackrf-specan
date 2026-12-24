#include "ui/panels/sweep_panel.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <array>
#include <utility>

#include "core/plan/radio_timing.hpp"
#include "core/text/frequency_text.hpp"
#include "ui/panels/range_list.hpp"

namespace specan::ui {
namespace {

constexpr std::uint64_t MHZ = 1'000'000;

constexpr std::array BIN_WIDTHS{500.0, 1e3,   2.5e3, 5e3,   10e3,  25e3,
                                50e3,  100e3, 250e3, 500e3, 1.25e6};
constexpr std::array<std::uint32_t, 6> DWELLS{1, 2, 4, 8, 16, 32};

struct Preset {
    const char* name;
    FrequencyRange range;
};

constexpr std::array PRESETS{
    Preset{QT_TRANSLATE_NOOP("Preset", "FM radio"), {88 * MHZ, 108 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "Airband"), {118 * MHZ, 137 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "433 MHz ISM"), {433 * MHZ, 435 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "868 MHz ISM"), {863 * MHZ, 870 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "915 MHz ISM"), {902 * MHZ, 928 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "2.4 GHz ISM"), {2400 * MHZ, 2500 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "5 GHz Wi-Fi"), {5150 * MHZ, 5895 * MHZ}},
    Preset{QT_TRANSLATE_NOOP("Preset", "Everything"), {1 * MHZ, 6000 * MHZ}},
};

template <typename T> using Choices = std::vector<std::pair<QString, T>>;

// A list that writes the chosen value to `target` and then calls `on_change`.
template <typename T, typename Function>
QComboBox* make_choice(const Choices<T>& choices, T& target, Function on_change) {
    auto* box = new QComboBox;
    for (const auto& [text, value] : choices) {
        box->addItem(text);
        if (value == target) {
            box->setCurrentIndex(box->count() - 1);
        }
    }
    QObject::connect(box, &QComboBox::activated, box, [choices, &target, on_change](int index) {
        target = choices[static_cast<std::size_t>(index)].second;
        on_change();
    });
    return box;
}

Choices<double> bin_width_choices(double current) {
    Choices<double> choices;
    bool has_current = false;
    for (const double width : BIN_WIDTHS) {
        choices.emplace_back(QString::fromStdString(format_frequency(width)), width);
        has_current = has_current || width == current;
    }
    if (!has_current) {
        choices.emplace_back(QString::fromStdString(format_frequency(current)), current);
    }
    return choices;
}

Choices<std::uint32_t> dwell_choices() {
    Choices<std::uint32_t> choices;
    for (const std::uint32_t blocks : DWELLS) {
        const double milliseconds = blocks * 1e3 * radio::BLOCK_SAMPLES / radio::SAMPLE_RATE_HZ;
        choices.emplace_back(QObject::tr("%1 ms").arg(milliseconds, 0, 'g', 2), blocks);
    }
    return choices;
}

QString format_duration(double seconds) {
    return seconds < 1.0 ? QObject::tr("%1 ms").arg(seconds * 1e3, 0, 'g', 3)
                         : QObject::tr("%1 s").arg(seconds, 0, 'g', 3);
}

} // namespace

SweepPanel::SweepPanel(const SweepConfig& config, QWidget* parent)
    : QGroupBox(tr("Frequency"), parent), config_(config), ranges_(new RangeList(config.ranges)),
      reject_spurs_(new QCheckBox(tr("Reject spurs"))), summary_(new QLabel) {
    const auto notify = [this] { emit config_changed(config_); };

    auto* form = new QFormLayout(this);
    form->addRow(ranges_);
    form->addRow(make_range_buttons());
    form->addRow(tr("Bin width"), make_choice(bin_width_choices(config_.bin_width_hz),
                                              config_.bin_width_hz, notify));
    form->addRow(tr("Dwell"), make_choice(dwell_choices(), config_.dwell_blocks, notify));
    form->addRow(tr("Window"),
                 make_choice<WindowType>({{tr("Hann"), WindowType::hann},
                                          {tr("Blackman-Harris"), WindowType::blackman_harris},
                                          {tr("Flat top"), WindowType::flat_top},
                                          {tr("Rectangular"), WindowType::rectangular}},
                                         config_.window, notify));
    form->addRow(tr("Detector"), make_choice<Detector>({{tr("Average"), Detector::average},
                                                        {tr("Peak"), Detector::peak}},
                                                       config_.detector, notify));

    auto* style = make_choice<SweepStyle>(
        {{tr("Clean"), SweepStyle::clean}, {tr("Fast (1.5×)"), SweepStyle::fast}}, config_.style,
        notify);
    style->setToolTip(tr("Fast uses the center of each tuning too, where the noise is slightly "
                         "higher. That is a narrow spot every 15 MHz."));
    form->addRow(tr("Sweep"), style);

    reject_spurs_->setToolTip(
        tr("Removes carriers that the HackRF produces by itself. Real transmissions that are both "
           "very short and very narrow can disappear too. Recordings that were made without it "
           "only lose the harmonics of the clock."));
    reject_spurs_->setChecked(config_.reject_spurs);
    connect(reject_spurs_, &QCheckBox::toggled, this, [this, notify](bool checked) {
        config_.reject_spurs = checked;
        notify();
    });
    form->addRow(reject_spurs_);

    auto* realtime = new QCheckBox(tr("Real time up to 15 MHz"));
    realtime->setToolTip(tr("Receives a single narrow range without gaps instead of sweeping it."));
    realtime->setChecked(config_.prefer_realtime);
    connect(realtime, &QCheckBox::toggled, this, [this, notify](bool checked) {
        config_.prefer_realtime = checked;
        notify();
    });
    form->addRow(realtime);

    summary_->setWordWrap(true);
    form->addRow(summary_);

    connect(ranges_, &RangeList::ranges_changed, this, [this, notify] {
        config_.ranges = ranges_->ranges();
        notify();
    });
}

QWidget* SweepPanel::make_range_buttons() {
    auto* presets = new QPushButton(tr("Presets"));
    auto* menu = new QMenu(presets);
    for (const Preset& preset : PRESETS) {
        menu->addAction(QCoreApplication::translate("Preset", preset.name), this,
                        [this, range = preset.range] { ranges_->set_ranges({range}); });
    }
    presets->setMenu(menu);

    auto* add = new QPushButton(tr("Add range"));
    connect(add, &QPushButton::clicked, this, [this] {
        std::vector<FrequencyRange> ranges = ranges_->ranges();
        const std::uint64_t start = ranges.empty() ? 100 * MHZ : ranges.back().stop_hz + 80 * MHZ;
        ranges.push_back({start, start + 20 * MHZ});
        ranges_->set_ranges(std::move(ranges));
    });

    auto* buttons = new QWidget;
    auto* layout = new QHBoxLayout(buttons);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(presets, 1);
    layout->addWidget(add, 1);
    return buttons;
}

void SweepPanel::set_ranges(std::vector<FrequencyRange> ranges) {
    ranges_->set_ranges(std::move(ranges));
}

void SweepPanel::set_radio_available(bool available) {
    for (auto* child : findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        child->setEnabled(available || child == reject_spurs_);
    }
}

void SweepPanel::show_plan(const SweepPlan& plan) {
    const QString pace = plan.is_realtime()
                             ? tr("Real time, no gaps")
                             : tr("%1 per sweep").arg(format_duration(plan.sweep_seconds()));
    summary_->setText(tr("%L1 bins of %2\n%3")
                          .arg(plan.bin_count)
                          .arg(QString::fromStdString(format_frequency(plan.bin_width_hz)), pace));
}

void SweepPanel::show_error(const QString& message) {
    summary_->setText(tr("Not applied: %1").arg(message));
}

} // namespace specan::ui
