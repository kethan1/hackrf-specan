#include "ui/main_window.hpp"

#include <QDockWidget>
#include <QScrollArea>
#include <QSplitter>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "core/plan/radio_timing.hpp"
#include "ui/panels/display_panel.hpp"
#include "ui/panels/gain_panel.hpp"
#include "ui/panels/sweep_panel.hpp"
#include "ui/plot/spectrum_plot.hpp"
#include "ui/plot/waterfall_plot.hpp"

namespace specan::ui {
namespace {

using namespace std::chrono_literals;

constexpr auto STATISTICS_INTERVAL = 1s;
constexpr double CONVERTER_FULL_SCALE = 128.0;
constexpr int CONVERTER_LIMIT = 127;

constexpr double LEVEL_HEADROOM_DB = 10.0;
constexpr double LEVEL_STEP_DB = 5.0;

// Includes fractions, since a wide sweep can take longer than the interval it is counted in.
double count_sweeps(const ProcessingStats& stats, const SweepPlan& plan) {
    const auto blocks =
        static_cast<double>(stats.transfers * Radio::MAX_TRANSFER_BYTES / radio::BLOCK_BYTES);
    const std::uint32_t blocks_on_air = plan.is_realtime() ? 1 : 1 + radio::DISCARDED_BLOCKS;
    return blocks * blocks_on_air * radio::BLOCK_SAMPLES / radio::SAMPLE_RATE_HZ /
           plan.sweep_seconds();
}

} // namespace

MainWindow::MainWindow(RadioFactory open_radio, const Settings& settings, QWidget* parent)
    : QMainWindow(parent), settings_(settings), session_(std::move(open_radio)) {
    setWindowTitle(tr("HackRF Specan"));
    build_tool_bar();
    build_plots();
    build_side_bar();
    build_status_bar();

    connect(&session_, &Session::frame_arrived, this, &MainWindow::show_frame);
    connect(&session_, &Session::status_changed, this, &MainWindow::show_status);
    connect(&view_, &ViewState::view_changed, this, &MainWindow::apply_display);
    connect(spectrum_, &SpectrumPlot::resized, this, &MainWindow::apply_display);

    apply_display();
    session_.set_gain(settings_.gain);
    configure(settings_.sweep);
    run_->setChecked(true);
}

void MainWindow::build_tool_bar() {
    auto* bar = addToolBar(tr("Controls"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    run_ = bar->addAction(tr("Run"));
    run_->setCheckable(true);
    run_->setShortcut(Qt::Key_F5);
    run_->setToolTip(tr("Start or stop the HackRF (F5)"));
    connect(run_, &QAction::toggled, this, [this](bool running) {
        session_.set_running(running);
        run_->setText(running ? tr("Stop") : tr("Run"));
    });

    hold_ = bar->addAction(tr("Hold"));
    hold_->setCheckable(true);
    hold_->setShortcut(Qt::Key_F6);
    hold_->setToolTip(tr("Freeze the screen while the HackRF keeps running (F6)"));
    connect(hold_, &QAction::toggled, this, &MainWindow::apply_display);

    bar->addSeparator();
    auto* show_all = bar->addAction(tr("Show all"), &view_, &ViewState::reset);
    show_all->setShortcut(Qt::Key_F7);
    show_all->setToolTip(tr("Undo all zooming (F7, or double-click a plot)"));

    sweep_visible_ = bar->addAction(tr("Sweep visible"), this, &MainWindow::sweep_visible_range);
    sweep_visible_->setShortcut(Qt::Key_F8);
    sweep_visible_->setToolTip(tr("Sweep only what is on the screen (F8)"));
}

void MainWindow::build_plots() {
    spectrum_ = new SpectrumPlot(view_);
    waterfall_ = new WaterfallPlot(view_);

    auto* plots = new QSplitter(Qt::Vertical);
    plots->setChildrenCollapsible(false);
    plots->addWidget(spectrum_);
    plots->addWidget(waterfall_);
    plots->setStretchFactor(0, 1);
    plots->setStretchFactor(1, 1);
    setCentralWidget(plots);
}

void MainWindow::build_side_bar() {
    sweep_panel_ = new SweepPanel(settings_.sweep);
    auto* gain_panel = new GainPanel(settings_.gain);
    display_panel_ = new DisplayPanel(settings_);

    connect(sweep_panel_, &SweepPanel::config_changed, this, &MainWindow::configure);
    connect(gain_panel, &GainPanel::gain_changed, this, [this](const GainSettings& gain) {
        settings_.gain = gain;
        session_.set_gain(gain);
        session_.restart_traces();
    });
    connect(display_panel_, &DisplayPanel::settings_changed, this, &MainWindow::apply_display);
    connect(display_panel_, &DisplayPanel::restart_requested, &session_, &Session::restart_traces);
    connect(display_panel_, &DisplayPanel::auto_scale_requested, this, &MainWindow::fit_levels);

    auto* panels = new QWidget;
    auto* layout = new QVBoxLayout(panels);
    layout->addWidget(sweep_panel_);
    layout->addWidget(gain_panel);
    layout->addWidget(display_panel_);
    layout->addStretch();

    auto* scroll_area = new QScrollArea;
    scroll_area->setWidgetResizable(true);
    scroll_area->setFrameShape(QFrame::NoFrame);
    scroll_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area->setWidget(panels);
    scroll_area->setMinimumWidth(panels->minimumSizeHint().width() + 24);

    auto* dock = new QDockWidget(tr("Settings"));
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    dock->setTitleBarWidget(new QWidget);
    dock->setWidget(scroll_area);
    addDockWidget(Qt::RightDockWidgetArea, dock);
}

void MainWindow::build_status_bar() {
    status_ = new QLabel;
    statistics_ = new QLabel;
    statusBar()->addWidget(status_, 1);
    statusBar()->addPermanentWidget(statistics_);

    statistics_clock_.start();
    connect(&statistics_timer_, &QTimer::timeout, this, &MainWindow::show_statistics);
    statistics_timer_.start(STATISTICS_INTERVAL);
}

void MainWindow::show_frame(const DisplayFrame* frame) {
    frame_ = frame;
    spectrum_->set_frame(frame);
    waterfall_->set_frame(frame);
}

void MainWindow::show_status() {
    const EngineStatus status = session_.engine().status();
    const QString radio = status.radio ? tr("%1, firmware %2")
                                             .arg(QString::fromStdString(status.radio->model),
                                                  QString::fromStdString(status.radio->firmware))
                                       : QString();
    switch (status.state) {
    case EngineState::stopped:
        status_->setText(tr("Stopped"));
        break;
    case EngineState::searching:
        status_->setText(QString::fromStdString(status.message));
        break;
    case EngineState::starting:
        status_->setText(tr("Starting %1").arg(radio));
        break;
    case EngineState::running:
        status_->setText(radio);
        break;
    }
}

void MainWindow::show_statistics() {
    const double seconds = static_cast<double>(statistics_clock_.restart()) / 1e3;
    const ProcessingStats stats = session_.engine().stats();
    const ProcessingStats recent = stats - std::exchange(last_stats_, stats);
    const int peak = session_.take_peak_magnitude();
    if (recent.transfers == 0) {
        statistics_->clear();
        return;
    }

    QString text;
    if (peak >= CONVERTER_LIMIT) {
        text += tr("Overload, reduce the gain") + "   ";
    } else if (peak > 0) {
        text +=
            tr("Headroom %1 dB").arg(-20.0 * std::log10(peak / CONVERTER_FULL_SCALE), 0, 'f', 0) +
            "   ";
    }
    if (recent.dropped_transfers > 0) {
        text += tr("%n transfer(s) dropped", nullptr, static_cast<int>(recent.dropped_transfers)) +
                "   ";
    }
    text +=
        tr("%1 sweeps/s").arg(count_sweeps(recent, *session_.engine().plan()) / seconds, 0, 'f', 1);
    statistics_->setText(text);
}

void MainWindow::configure(const SweepConfig& config) {
    try {
        const auto previous_plan = session_.engine().plan();
        session_.configure(config);
        settings_.sweep = config;

        const auto plan = session_.engine().plan();
        sweep_panel_->show_plan(*plan);
        hold_->setChecked(false);
        if (previous_plan && !plan->covers_same_bands(*previous_plan)) {
            view_.reset();
        }
        apply_display();
    } catch (const PlanError& error) {
        sweep_panel_->show_error(QString::fromStdString(error.what()));
    }
}

void MainWindow::apply_display() {
    session_.apply({
        .viewport = {.left = view_.left(),
                     .right = view_.right(),
                     .columns = static_cast<std::uint32_t>(spectrum_->column_count())},
        .traces = settings_.traces,
        .average_length = settings_.average_length,
        .waterfall_rows_per_second = settings_.waterfall_rows_per_second,
        .reject_spurs = settings_.sweep.reject_spurs,
        .frozen = hold_->isChecked(),
    });
    spectrum_->set_levels(settings_.levels);
    spectrum_->set_peaks_visible(settings_.show_peaks);
    waterfall_->set_levels(settings_.levels);
    waterfall_->set_palette(settings_.palette);
    sweep_visible_->setEnabled(view_.is_zoomed());
}

void MainWindow::sweep_visible_range() {
    const auto plan = session_.engine().plan();
    const double first_bin = view_.left() * plan->bin_count;
    const double last_bin = view_.right() * plan->bin_count - 1.0;

    std::vector<FrequencyRange> ranges;
    for (const Band& band : plan->bands) {
        const double first = std::max(first_bin, double(band.first_bin));
        const double last = std::min(last_bin, double(band.first_bin) + band.bin_count - 1.0);
        if (first < last) {
            ranges.push_back({static_cast<std::uint64_t>(plan->frequency_at(first)),
                              static_cast<std::uint64_t>(plan->frequency_at(last))});
        }
    }
    if (!ranges.empty()) {
        sweep_panel_->set_ranges(std::move(ranges));
    }
}

void MainWindow::fit_levels() {
    if (frame_ == nullptr) {
        return;
    }
    double lowest = std::numeric_limits<double>::max();
    double highest = std::numeric_limits<double>::lowest();
    for (const DisplayFrame::Trace& trace : frame_->traces) {
        if (!trace.empty()) {
            lowest = std::min<double>(lowest, std::ranges::min(trace));
            highest = std::max<double>(highest, std::ranges::max(trace));
        }
    }
    if (lowest > highest) {
        return;
    }

    settings_.levels.bottom_db =
        std::max(-200.0, std::floor((lowest - LEVEL_HEADROOM_DB) / LEVEL_STEP_DB) * LEVEL_STEP_DB);
    settings_.levels.top_db =
        std::ceil((highest + LEVEL_HEADROOM_DB) / LEVEL_STEP_DB) * LEVEL_STEP_DB;
    display_panel_->set_levels(settings_.levels);
    apply_display();
}

} // namespace specan::ui
