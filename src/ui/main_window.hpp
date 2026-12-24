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

class DisplayPanel;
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

  private:
    void build_tool_bar();
    void build_plots();
    void build_side_bar();
    void build_status_bar();

    void show_frame(const DisplayFrame* frame);
    void show_status();
    void show_statistics();

    void configure(const SweepConfig& config);
    void apply_display();
    void sweep_visible_range();
    void fit_levels();

    Settings settings_;
    ViewState view_;
    Session session_;
    const DisplayFrame* frame_ = nullptr;

    QAction* run_ = nullptr;
    QAction* hold_ = nullptr;
    QAction* sweep_visible_ = nullptr;
    SpectrumPlot* spectrum_ = nullptr;
    WaterfallPlot* waterfall_ = nullptr;
    SweepPanel* sweep_panel_ = nullptr;
    DisplayPanel* display_panel_ = nullptr;
    QLabel* status_ = nullptr;
    QLabel* statistics_ = nullptr;

    QTimer statistics_timer_;
    QElapsedTimer statistics_clock_;
    ProcessingStats last_stats_;
};

} // namespace specan::ui
