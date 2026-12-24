#pragma once

#include <QCheckBox>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include <array>
#include <vector>

#include "core/bandplan/band_plan.hpp"
#include "ui/panels/section.hpp"

namespace specan::ui {

// Chooses the services whose bands are marked in the spectrum, and scans them.
class BandPanel final : public Section {
    Q_OBJECT

  public:
    BandPanel(Region region, const BandSelection& selection, QWidget* parent = nullptr);

    [[nodiscard]] Region region() const noexcept {
        return region_;
    }
    [[nodiscard]] const BandSelection& selection() const noexcept {
        return selection_;
    }

    void set_radio_available(bool available);

  signals:
    void selection_changed();
    void scan_requested(const std::vector<specan::FrequencyRange>& ranges);

  private:
    void rebuild_menus();
    void update_scan_button();

    Region region_;
    BandSelection selection_;
    bool radio_is_available_ = true;
    std::array<QToolButton*, BAND_CATEGORIES> single_bands_{};
    QPushButton* scan_;
};

} // namespace specan::ui
