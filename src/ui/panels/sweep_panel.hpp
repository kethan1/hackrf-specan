#pragma once

#include <QCheckBox>
#include <QLabel>
#include <vector>

#include "core/plan/sweep_config.hpp"
#include "ui/panels/section.hpp"

namespace specan::ui {

class RangeList;

class SweepPanel final : public Section {
    Q_OBJECT

  public:
    explicit SweepPanel(const SweepConfig& config, QWidget* parent = nullptr);

    void set_ranges(std::vector<FrequencyRange> ranges);

    // Without a radio, only what also applies to recordings can be changed.
    void set_radio_available(bool available);

    // Says why the last change was not applied. An empty message means that it was.
    void show_error(const QString& message);

  signals:
    void config_changed(const specan::SweepConfig& config);

  private:
    [[nodiscard]] QWidget* make_range_area();

    SweepConfig config_;
    RangeList* ranges_;
    QCheckBox* reject_spurs_;
    QLabel* error_;
    std::vector<QWidget*> radio_controls_;
};

} // namespace specan::ui
