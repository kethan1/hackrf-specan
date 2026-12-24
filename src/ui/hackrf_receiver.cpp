#include "ui/hackrf_receiver.hpp"

#include <QMetaObject>
#include <cmath>
#include <utility>

#include "core/plan/radio_timing.hpp"
#include "ui/gain_panel.hpp"
#include "ui/sweep_panel.hpp"

namespace specan::ui {
namespace {

constexpr double CONVERTER_FULL_SCALE = 128.0;
constexpr int CONVERTER_LIMIT = 127;

double count_sweeps(const ProcessingStats& stats, const SweepPlan& plan) {
    const auto blocks =
        static_cast<double>(stats.transfers * Radio::MAX_TRANSFER_BYTES / radio::BLOCK_BYTES);
    const std::uint32_t blocks_on_air = plan.is_realtime() ? 1 : 1 + radio::DISCARDED_BLOCKS;
    return blocks * blocks_on_air * radio::BLOCK_SAMPLES / radio::SAMPLE_RATE_HZ /
           plan.sweep_seconds();
}

} // namespace

HackrfReceiver::HackrfReceiver(RadioFactory open_radio, const RadioSettings& settings,
                               SpectrumConsumer& consumer, QObject* parent)
    : Receiver(parent), settings_(settings), engine_(std::move(open_radio), consumer, [this] {
          QMetaObject::invokeMethod(this, &Receiver::status_changed, Qt::QueuedConnection);
      }) {
    engine_.set_gain(settings_.gain);
    configure(settings_.sweep);
}

void HackrfReceiver::configure(const SweepConfig& config) {
    QString problem;
    try {
        engine_.configure(config);
        settings_.sweep = config;
        emit sweep_changed();
    } catch (const PlanError& error) {
        problem = QString::fromStdString(error.what());
    }
    if (sweep_panel_ != nullptr) {
        sweep_panel_->show_error(problem);
    }
}

void HackrfReceiver::set_gain(const GainSettings& gain) {
    settings_.gain = gain;
    engine_.set_gain(gain);
    emit gain_changed();
}

QString HackrfReceiver::name() const {
    return "HackRF";
}

QWidget* HackrfReceiver::make_sweep_panel() {
    sweep_panel_ = new SweepPanel(settings_.sweep);
    connect(sweep_panel_, &SweepPanel::config_changed, this, &HackrfReceiver::configure);
    return sweep_panel_;
}

QWidget* HackrfReceiver::make_gain_panel() {
    gain_panel_ = new GainPanel(settings_.gain);
    connect(gain_panel_, &GainPanel::gain_changed, this, &HackrfReceiver::set_gain);
    return gain_panel_;
}

void HackrfReceiver::set_running(bool running) {
    running ? engine_.start() : engine_.stop();
}

void HackrfReceiver::set_ranges(std::vector<FrequencyRange> ranges) {
    sweep_panel_->set_ranges(std::move(ranges));
}

void HackrfReceiver::set_available(bool available) {
    sweep_panel_->set_radio_available(available);
    gain_panel_->setEnabled(available);
}

void HackrfReceiver::refresh() {
    engine_.refresh();
}

std::shared_ptr<const SpectrumLayout> HackrfReceiver::layout() const {
    return engine_.plan();
}

std::optional<double> HackrfReceiver::sweep_seconds() const {
    const auto plan = engine_.plan();
    return plan->is_realtime() ? std::nullopt : std::optional(plan->sweep_seconds());
}

bool HackrfReceiver::rejects_spurs() const {
    return settings_.sweep.reject_spurs;
}

ReceiverStatus HackrfReceiver::status() const {
    using State = ReceiverStatus::State;
    const EngineStatus status = engine_.status();
    const QString radio = status.radio ? tr("%1, firmware %2")
                                             .arg(QString::fromStdString(status.radio->model),
                                                  QString::fromStdString(status.radio->firmware))
                                       : QString();
    switch (status.state) {
    case EngineState::stopped:
        break;
    case EngineState::searching:
        return {State::searching, QString::fromStdString(status.message)};
    case EngineState::starting:
        return {State::starting, radio};
    case EngineState::running:
        return {State::running, radio};
    }
    return {State::stopped, radio};
}

ReceiverStatistics HackrfReceiver::take_statistics() {
    const ProcessingStats stats = engine_.stats();
    const ProcessingStats recent = stats - std::exchange(last_stats_, stats);
    const int peak = engine_.take_peak_magnitude();

    ReceiverStatistics statistics{.sweeps = count_sweeps(recent, *engine_.plan()),
                                  .headroom_db = std::nullopt,
                                  .is_overloaded = peak >= CONVERTER_LIMIT,
                                  .loss = {}};
    if (peak > 0) {
        statistics.headroom_db = -20.0 * std::log10(peak / CONVERTER_FULL_SCALE);
    }
    if (recent.dropped_transfers > 0) {
        statistics.loss =
            tr("%n transfer(s) dropped", nullptr, static_cast<int>(recent.dropped_transfers));
    }
    return statistics;
}

void HackrfReceiver::save_settings(QSettings& store) const {
    save_radio_settings(store, settings_);
}

} // namespace specan::ui
