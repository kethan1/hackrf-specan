#pragma once

#include <QAction>
#include <QElapsedTimer>
#include <QLabel>
#include <QMainWindow>
#include <QTimer>

#include "ui/plot/view_state.hpp"
#include "ui/session.hpp"
#include "ui/settings.hpp"

namespace specan::ui {

class BandPanel;
class DisplayPanel;
class GainPanel;
class PlaybackBar;
class SpectrumPlot;
class SweepPanel;
class WaterfallPlot;

class MainWindow final : public QMainWindow {
    Q_OBJECT

  public:
    MainWindow(RadioFactory open_radio, const Settings& settings, QWidget* parent = nullptr);

    [[nodiscard]] const Settings& settings() const noexcept {
        return settings_;
    }

    void open_recording(const QString& path);

  private:
    void build_tool_bar();
    void build_plots();
    void build_side_bar();
    void build_status_bar();

    void show_frame(const DisplayFrame* frame);
    void show_status();
    void show_statistics();
    void show_recording_status();

    void configure(const SweepConfig& config);
    void apply_display();
    void show_bands();
    void sweep_visible_range();
    void fit_levels();

    void set_recording(bool recording);
    void choose_recording();
    void close_recording();
    void set_radio_available(bool available);

    Settings settings_;
    ViewState view_;
    Session session_;
    const DisplayFrame* frame_ = nullptr;

    QAction* run_ = nullptr;
    QAction* hold_ = nullptr;
    QAction* sweep_visible_ = nullptr;
    QAction* record_ = nullptr;
    SpectrumPlot* spectrum_ = nullptr;
    WaterfallPlot* waterfall_ = nullptr;
    PlaybackBar* playback_bar_ = nullptr;
    SweepPanel* sweep_panel_ = nullptr;
    BandPanel* band_panel_ = nullptr;
    GainPanel* gain_panel_ = nullptr;
    DisplayPanel* display_panel_ = nullptr;
    QLabel* status_ = nullptr;
    QLabel* recording_status_ = nullptr;
    QLabel* statistics_ = nullptr;

    QTimer statistics_timer_;
    QElapsedTimer statistics_clock_;
    ProcessingStats last_stats_;

    // Whether the radio was running before a recording was opened.
    bool resume_radio_ = false;
};

} // namespace specan::ui
