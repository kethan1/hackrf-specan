#pragma once

#include <QCheckBox>
#include <QLabel>

#include "device/gain_settings.hpp"
#include "ui/panels/section.hpp"

namespace specan::ui {

class GainPanel final : public Section {
    Q_OBJECT

  public:
    explicit GainPanel(const GainSettings& gain, QWidget* parent = nullptr);

  signals:
    void gain_changed(const specan::GainSettings& gain);

  private:
    [[nodiscard]] QWidget* make_slider(int& target_db, int step_db, int maximum_db);
    [[nodiscard]] QCheckBox* make_switch(bool& target, const QString& text, const QString& hint);
    void notify();

    GainSettings gain_;
    QLabel* total_;
};

} // namespace specan::ui
