#include "ui/main_window.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QScrollArea>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "core/plan/radio_timing.hpp"
#include "ui/panels/band_panel.hpp"
#include "ui/panels/display_panel.hpp"
#include "ui/panels/gain_panel.hpp"
#include "ui/panels/sweep_panel.hpp"
#include "ui/plot/playback_bar.hpp"
#include "ui/plot/plot_text.hpp"
#include "ui/plot/spectrum_plot.hpp"
#include "ui/plot/waterfall_plot.hpp"
#include "ui/theme/colors.hpp"
#include "ui/theme/control_style.hpp"
#include "ui/theme/icons.hpp"
#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

using namespace std::chrono_literals;

constexpr auto STATISTICS_INTERVAL = 1s;
constexpr qint64 WARNING_DURATION_MS = 3000;

constexpr int SIDE_BAR_WIDTH = 312;
constexpr int WIDEST_SIDE_BAR = 400;

constexpr double CONVERTER_FULL_SCALE = 128.0;
constexpr int CONVERTER_LIMIT = 127;

const QString FILE_SUFFIX = QString(".") + recording::FILE_EXTENSION;

constexpr double LEVEL_HEADROOM_DB = 10.0;
constexpr double LEVEL_STEP_DB = 5.0;

QString recording_directory() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath("HackRF Specan");
}

std::filesystem::path to_path(const QString& path) {
    return path.toStdU16String();
}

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
    show_bands();
    session_.set_gain(settings_.gain);
    configure(settings_.sweep);
    set_running(true);
}

void MainWindow::build_tool_bar() {
    auto* bar = addToolBar(tr("Controls"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    bar->setContextMenuPolicy(Qt::PreventContextMenu);

    run_ = bar->addAction(tr("Run"), this, [this] { set_running(!is_running_); });
    run_->setShortcut(Qt::Key_F5);
    run_->setToolTip(tr("Start or stop the HackRF (F5)"));
    run_button_ = bar->widgetForAction(run_);

    hold_ = bar->addAction(make_icon(Icon::hold, colors::TEXT), tr("Hold"));
    hold_->setCheckable(true);
    hold_->setShortcut(Qt::Key_F6);
    hold_->setToolTip(tr("Freeze the screen while the HackRF keeps running (F6)"));
    connect(hold_, &QAction::toggled, this, &MainWindow::apply_display);

    bar->addSeparator();
    record_ = bar->addAction(make_icon(Icon::record, colors::WARNING), tr("Record"));
    record_->setCheckable(true);
    record_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    record_->setToolTip(tr("Record the spectrum to a file (Ctrl+R)"));
    connect(record_, &QAction::toggled, this, &MainWindow::set_recording);

    auto* open = bar->addAction(tr("Open recording"), this, &MainWindow::choose_recording);
    open->setShortcut(QKeySequence::Open);

    auto* spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spacer);

    sweep_visible_ = bar->addAction(tr("Sweep visible"), this, &MainWindow::sweep_visible_range);
    sweep_visible_->setShortcut(Qt::Key_F8);
    sweep_visible_->setToolTip(tr("Sweep only what is on the screen (F8)"));

    show_all_ = bar->addAction(tr("Show all"), &view_, &ViewState::reset);
    show_all_->setShortcut(Qt::Key_F7);
    show_all_->setToolTip(tr("Undo all zooming (F7, or double-click a plot)"));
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

    playback_bar_ = new PlaybackBar;
    connect(playback_bar_, &PlaybackBar::close_requested, this, &MainWindow::close_recording);

    auto* stage = new QWidget;
    auto* layout = new QVBoxLayout(stage);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(plots, 1);
    layout->addWidget(playback_bar_);

    auto* columns = new QSplitter(Qt::Horizontal);
    columns->setChildrenCollapsible(false);
    columns->addWidget(stage);
    columns->setStretchFactor(0, 1);
    setCentralWidget(columns);
}

void MainWindow::build_side_bar() {
    sweep_panel_ = new SweepPanel(settings_.sweep);
    gain_panel_ = new GainPanel(settings_.gain);
    display_panel_ = new DisplayPanel(settings_);

    band_panel_ = new BandPanel(settings_.region, settings_.bands);

    connect(sweep_panel_, &SweepPanel::config_changed, this, &MainWindow::configure);
    connect(band_panel_, &BandPanel::scan_requested, sweep_panel_, &SweepPanel::set_ranges);
    connect(band_panel_, &BandPanel::selection_changed, this, &MainWindow::show_bands);
    connect(gain_panel_, &GainPanel::gain_changed, this, [this](const GainSettings& gain) {
        settings_.gain = gain;
        session_.set_gain(gain);
        session_.restart_traces();
    });
    connect(display_panel_, &DisplayPanel::settings_changed, this, &MainWindow::apply_display);
    connect(display_panel_, &DisplayPanel::restart_requested, &session_, &Session::restart_traces);
    connect(display_panel_, &DisplayPanel::auto_scale_requested, this, &MainWindow::fit_levels);

    auto* panels = new QWidget;
    auto* layout = new QVBoxLayout(panels);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(sweep_panel_);
    layout->addWidget(band_panel_);
    layout->addWidget(gain_panel_);
    layout->addWidget(display_panel_);
    layout->addStretch();

    auto* side_bar = new QScrollArea;
    side_bar->setWidgetResizable(true);
    side_bar->setFrameShape(QFrame::NoFrame);
    side_bar->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    side_bar->setWidget(panels);
    side_bar->setMinimumWidth(SIDE_BAR_WIDTH);
    side_bar->setMaximumWidth(WIDEST_SIDE_BAR);
    QPalette palette = side_bar->palette();
    palette.setColor(QPalette::Window, colors::PANEL);
    side_bar->setPalette(palette);

    static_cast<QSplitter*>(centralWidget())->addWidget(side_bar);
}

void MainWindow::build_status_bar() {
    status_dot_ = new QLabel;
    status_ = new QLabel;
    recording_status_ = new QLabel;
    statistics_ = new QLabel;
    recording_status_->setFont(figure_font());
    statistics_->setFont(figure_font());

    statusBar()->setSizeGripEnabled(false);
    statusBar()->setContentsMargins(16, 4, 16, 4);
    statusBar()->addWidget(status_dot_);
    statusBar()->addWidget(status_, 1);
    statusBar()->addPermanentWidget(recording_status_);
    statusBar()->addPermanentWidget(statistics_);

    statistics_clock_.start();
    connect(&statistics_timer_, &QTimer::timeout, this, &MainWindow::show_statistics);
    connect(&statistics_timer_, &QTimer::timeout, this, &MainWindow::show_recording_status);
    statistics_timer_.start(STATISTICS_INTERVAL);
}

void MainWindow::show_frame(const DisplayFrame* frame) {
    frame_ = frame;
    spectrum_->set_frame(frame);
    waterfall_->set_frame(frame);
}

void MainWindow::show_status() {
    if (session_.player() != nullptr) {
        return;
    }
    const EngineStatus status = session_.engine().status();
    const QString radio = status.radio ? tr("%1, firmware %2")
                                             .arg(QString::fromStdString(status.radio->model),
                                                  QString::fromStdString(status.radio->firmware))
                                       : QString();
    switch (status.state) {
    case EngineState::stopped:
        set_status(tr("Stopped"), colors::MUTED_TEXT);
        break;
    case EngineState::searching:
        set_status(QString::fromStdString(status.message), colors::WARNING);
        break;
    case EngineState::starting:
        set_status(tr("Starting %1").arg(radio), colors::MUTED_TEXT);
        break;
    case EngineState::running:
        set_status(radio, colors::RUNNING);
        break;
    }
}

void MainWindow::set_status(const QString& text, const QColor& color) {
    status_dot_->setPixmap(make_dot(color).pixmap(QSize(16, 16), devicePixelRatioF()));
    status_->setText(text);
}

void MainWindow::show_statistics() {
    const double seconds = static_cast<double>(statistics_clock_.restart()) / 1e3;
    const ProcessingStats stats = session_.engine().stats();
    const ProcessingStats recent = stats - std::exchange(last_stats_, stats);
    const int peak = session_.take_peak_magnitude();
    if (peak >= CONVERTER_LIMIT && is_running_) {
        overload_age_.start();
    }
    const bool is_overloaded =
        overload_age_.isValid() && !overload_age_.hasExpired(WARNING_DURATION_MS);
    spectrum_->set_warning(is_overloaded ? tr("Overload, lower the gain") : QString());
    if (recent.transfers == 0 || !is_running_) {
        statistics_->clear();
        return;
    }

    QStringList items;
    if (recent.dropped_transfers > 0) {
        items.append(
            tr("%n transfer(s) dropped", nullptr, static_cast<int>(recent.dropped_transfers)));
    }
    if (peak > 0) {
        const double headroom = -20.0 * std::log10(peak / CONVERTER_FULL_SCALE);
        items.append(tr("%1 dB headroom").arg(headroom, 2, 'f', 0));
    }
    items.append(tr("%1 sweeps/s")
                     .arg(count_sweeps(recent, *session_.engine().plan()) / seconds, 6, 'f', 1));
    statistics_->setText(items.join("   "));
}

void MainWindow::set_running(bool running) {
    is_running_ = running;
    session_.set_running(running);

    // Starting is the main thing to do while nothing runs. Stopping is not.
    run_->setText(running ? tr("Stop") : tr("Run"));
    run_->setIcon(running ? make_icon(Icon::stop, colors::TEXT)
                          : make_icon(Icon::run, colors::ON_ACCENT));
    run_button_->setProperty(ControlStyle::PRIMARY, !running);
    run_button_->update();
    if (!running) {
        overload_age_.invalidate();
        spectrum_->set_warning({});
        statistics_->clear();
    }
}

void MainWindow::configure(const SweepConfig& config) {
    try {
        const auto previous_plan = session_.engine().plan();
        session_.configure(config);
        settings_.sweep = config;

        const auto plan = session_.engine().plan();
        sweep_panel_->show_error({});
        spectrum_->set_sweep_time(plan->is_realtime() ? tr("real time")
                                                      : duration_text(plan->sweep_seconds()));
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
    sweep_visible_->setEnabled(view_.is_zoomed() && session_.player() == nullptr);
    show_all_->setEnabled(view_.is_zoomed());
}

void MainWindow::show_bands() {
    settings_.region = band_panel_->region();
    settings_.bands = band_panel_->selection();
    spectrum_->set_bands(find_bands(settings_.region, settings_.bands));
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

void MainWindow::set_recording(bool recording) {
    if (!recording) {
        session_.stop_recording();
        recording_status_->clear();
        return;
    }

    const QDir directory(recording_directory());
    const QString name = QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss");
    try {
        directory.mkpath(".");
        session_.start_recording(to_path(directory.filePath(name + FILE_SUFFIX)));
        recording_status_->setToolTip(directory.path());
        show_recording_status();
    } catch (const recording::RecordingError& error) {
        record_->setChecked(false);
        QMessageBox::warning(this, tr("Record"), QString::fromStdString(error.what()));
    }
}

void MainWindow::show_recording_status() {
    const auto status = session_.recording_status();
    if (!status) {
        return;
    }
    if (status->has_failed) {
        record_->setChecked(false);
        QMessageBox::warning(this, tr("Record"),
                             tr("The recording has stopped because it could not be written. "
                                "Is the disk full?"));
        return;
    }
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(status->length).count();
    recording_status_->setText(
        tr("Recording %1:%2, %3")
            .arg(seconds / 60)
            .arg(seconds % 60, 2, 10, QChar('0'))
            .arg(locale().formattedDataSize(static_cast<qint64>(status->bytes), 1,
                                            QLocale::DataSizeSIFormat)));
}

void MainWindow::choose_recording() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open recording"), recording_directory(), tr("Recordings (*%1)").arg(FILE_SUFFIX));
    if (!path.isEmpty()) {
        open_recording(path);
    }
}

void MainWindow::open_recording(const QString& path) {
    const bool was_playing = session_.player() != nullptr;
    playback_bar_->detach();
    try {
        session_.open_recording(to_path(path));
    } catch (const recording::RecordingError& error) {
        QMessageBox::warning(this, tr("Open recording"), QString::fromStdString(error.what()));
        if (was_playing) {
            playback_bar_->attach(session_.player());
        }
        return;
    }

    if (!was_playing) {
        resume_radio_ = is_running_;
        record_->setChecked(false);
        hold_->setChecked(false);
        set_running(false);
        set_radio_available(false);
    }
    view_.reset();
    playback_bar_->attach(session_.player());

    const auto recorded_at = session_.player()->started_at().time_since_epoch();
    const auto date = QDateTime::fromMSecsSinceEpoch(
        std::chrono::duration_cast<std::chrono::milliseconds>(recorded_at).count());
    set_status(tr("%1, recorded on %2")
                   .arg(QFileInfo(path).fileName(), locale().toString(date, QLocale::ShortFormat)),
               colors::DATA);
    spectrum_->set_sweep_time({});
}

void MainWindow::close_recording() {
    playback_bar_->detach();
    session_.close_recording();
    set_radio_available(true);
    view_.reset();
    show_status();
    configure(settings_.sweep);
    set_running(resume_radio_);
}

void MainWindow::set_radio_available(bool available) {
    for (QAction* action : {run_, hold_, record_}) {
        action->setEnabled(available);
    }
    sweep_panel_->set_radio_available(available);
    band_panel_->set_radio_available(available);
    gain_panel_->setEnabled(available);
    apply_display();
}

} // namespace specan::ui
