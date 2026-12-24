#pragma once

#include <QGroupBox>
#include <QLabel>

#include "core/plan/sweep_config.hpp"
#include "core/plan/sweep_plan.hpp"

namespace specan::ui {

class RangeList;

class SweepPanel final : public QGroupBox {
    Q_OBJECT

  public:
    explicit SweepPanel(const SweepConfig& config, QWidget* parent = nullptr);

    void set_ranges(std::vector<FrequencyRange> ranges);

    // The outcome of the last change.
    void show_plan(const SweepPlan& plan);
    void show_error(const QString& message);

  signals:
    void config_changed(const specan::SweepConfig& config);

  private:
    [[nodiscard]] QWidget* make_range_buttons();

    SweepConfig config_;
    RangeList* ranges_;
    QLabel* summary_;
};

} // namespace specan::ui
