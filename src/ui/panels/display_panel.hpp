#pragma once

#include <QSpinBox>

#include "ui/panels/section.hpp"
#include "ui/settings.hpp"

namespace specan::ui {

// Everything that only concerns the screen: traces, levels and colors.
class DisplayPanel final : public Section {
    Q_OBJECT

  public:
    // Edits `settings` in place.
    explicit DisplayPanel(Settings& settings, QWidget* parent = nullptr);

    void set_levels(const LevelRange& levels);

  signals:
    void settings_changed();
    void restart_requested();
    void auto_scale_requested();

  private:
    [[nodiscard]] QWidget* make_trace_switch(TraceKind kind, const QString& name);
    [[nodiscard]] QWidget* make_levels();
    [[nodiscard]] QSpinBox* make_level_box();

    Settings& settings_;
    QSpinBox* bottom_ = nullptr;
    QSpinBox* top_ = nullptr;
};

} // namespace specan::ui
