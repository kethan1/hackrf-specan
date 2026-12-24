#include "ui/gain_panel.hpp"

#include "specan/ui/panels/gain_slider.hpp"
#include "specan/ui/theme/theme.hpp"

namespace specan::ui {

GainPanel::GainPanel(const GainSettings& gain, QWidget* parent)
    : Section(tr("Gain"), parent), gain_(gain), total_(new QLabel(gain_text(gain.total_db()))) {
    total_->setFont(figure_font());
    total_->setToolTip(tr("Total gain"));
    set_header_widget(total_);

    const auto notify_window = [this] { notify(); };
    add_row(tr("LNA"), make_gain_slider({.lowest_db = 0,
                                         .highest_db = GainSettings::LNA_MAX_DB,
                                         .step_db = GainSettings::LNA_STEP_DB},
                                        gain_.lna_db, notify_window));
    add_row(tr("VGA"), make_gain_slider({.lowest_db = 0,
                                         .highest_db = GainSettings::VGA_MAX_DB,
                                         .step_db = GainSettings::VGA_STEP_DB},
                                        gain_.vga_db, notify_window));
    add_row(
        make_switch(
            gain_.amp, tr("Amplifier"),
            tr("Adds %1 dB. Strong signals can destroy the amplifier.").arg(GainSettings::AMP_DB)),
        make_switch(gain_.antenna_power, tr("Antenna power"),
                    tr("Puts 3.3 V on the antenna port. Only for active antennas and "
                       "preamplifiers that need it.")));
}

QCheckBox* GainPanel::make_switch(bool& target, const QString& text, const QString& hint) {
    auto* box = new QCheckBox(text);
    box->setToolTip(hint);
    box->setChecked(target);
    connect(box, &QCheckBox::toggled, this, [this, &target](bool checked) {
        target = checked;
        notify();
    });
    return box;
}

void GainPanel::notify() {
    total_->setText(gain_text(gain_.total_db()));
    emit gain_changed(gain_);
}

} // namespace specan::ui
