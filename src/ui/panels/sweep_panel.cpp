#include "ui/panels/sweep_panel.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QScrollArea>
#include <algorithm>
#include <array>
#include <utility>

#include "core/plan/radio_timing.hpp"
#include "core/text/frequency_text.hpp"
#include "ui/panels/range_list.hpp"

namespace specan::ui {
namespace {

constexpr std::uint64_t MHZ = 1'000'000;

constexpr std::array BIN_WIDTHS{500.0, 1e3, 2.5e3, 5e3, 10e3, 25e3, 50e3, 100e3, 250e3, 500e3};
constexpr std::array<std::uint32_t, 6> DWELLS{1, 2, 4, 8, 16, 32};

constexpr int VISIBLE_RANGES = 5;

constexpr FrequencyRange FULL_RANGE{1 * MHZ, 6000 * MHZ};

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

} // namespace

SweepPanel::SweepPanel(const SweepConfig& config, QWidget* parent)
    : Section(tr("Frequency"), parent), config_(config), ranges_(new RangeList(config.ranges)),
      reject_spurs_(new QCheckBox(tr("Reject spurs"))), error_(new QLabel) {
    const auto notify = [this] { emit config_changed(config_); };

    auto* add = new QPushButton(tr("Add range"));
    connect(add, &QPushButton::clicked, this, [this] {
        std::vector<FrequencyRange> ranges = ranges_->ranges();
        const std::uint64_t start = ranges.empty() ? 100 * MHZ : ranges.back().stop_hz + 80 * MHZ;
        ranges.push_back({start, start + 20 * MHZ});
        ranges_->set_ranges(std::move(ranges));
    });
    auto* full = new QPushButton(tr("Full range"));
    connect(full, &QPushButton::clicked, this, [this] { ranges_->set_ranges({FULL_RANGE}); });

    auto* range_area = make_range_area();
    add_row(range_area);
    add_row(add, full);

    auto* bin_width =
        make_choice(bin_width_choices(config_.bin_width_hz), config_.bin_width_hz, notify);
    auto* dwell = make_choice(dwell_choices(), config_.dwell_blocks, notify);
    auto* window = make_choice<WindowType>({{tr("Hann"), WindowType::hann},
                                            {tr("Blackman-Harris"), WindowType::blackman_harris},
                                            {tr("Flat top"), WindowType::flat_top},
                                            {tr("Rectangular"), WindowType::rectangular}},
                                           config_.window, notify);
    auto* detector =
        make_choice<Detector>({{tr("Average"), Detector::average}, {tr("Peak"), Detector::peak}},
                              config_.detector, notify);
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

    reject_spurs_->setToolTip(
        tr("Removes carriers that the HackRF produces by itself. Real transmissions that are both "
           "very short and very narrow can disappear too. Recordings that were made without it "
           "only lose the harmonics of the clock."));
    reject_spurs_->setChecked(config_.reject_spurs);
    connect(reject_spurs_, &QCheckBox::toggled, this, [this, notify](bool checked) {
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
    add_row(reject_spurs_, realtime);

    error_->setWordWrap(true);
    error_->hide();
    add_row(error_);

    radio_controls_ = {range_area, add, full, bin_width, dwell, window, detector, style, realtime};
    connect(ranges_, &RangeList::ranges_changed, this, [this, notify] {
        config_.ranges = ranges_->ranges();
        notify();
    });
}

// Follows the number of ranges up to a limit, and scrolls beyond it.
QWidget* SweepPanel::make_range_area() {
    auto* area = new QScrollArea;
    area->setWidget(ranges_);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    const auto fit_height = [this, area] {
        const int count = static_cast<int>(ranges_->ranges().size());
        area->setFixedHeight(RangeList::height_of_lines(std::min(count, VISIBLE_RANGES)));
    };
    connect(ranges_, &RangeList::ranges_changed, area, fit_height);
    fit_height();
    return area;
}

void SweepPanel::set_ranges(std::vector<FrequencyRange> ranges) {
    ranges_->set_ranges(std::move(ranges));
}

void SweepPanel::set_radio_available(bool available) {
    for (QWidget* control : radio_controls_) {
        control->setEnabled(available);
    }
}

void SweepPanel::show_error(const QString& message) {
    error_->setText(tr("Not applied: %1").arg(message));
    error_->setVisible(!message.isEmpty());
}

} // namespace specan::ui
