#include "ui/panels/gain_panel.hpp"

#include <QSlider>

#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

QString decibels(int value) {
    return QObject::tr("%1 dB").arg(value);
}

} // namespace

GainPanel::GainPanel(const GainSettings& gain, QWidget* parent)
    : Section(tr("Gain"), parent), gain_(gain), total_(new QLabel(decibels(gain.total_db()))) {
    total_->setFont(figure_font());
    total_->setToolTip(tr("Total gain"));
    set_header_widget(total_);

    add_row(tr("LNA"),
            make_slider(gain_.lna_db, GainSettings::LNA_STEP_DB, GainSettings::LNA_MAX_DB));
    add_row(tr("VGA"),
            make_slider(gain_.vga_db, GainSettings::VGA_STEP_DB, GainSettings::VGA_MAX_DB));
    add_row(
        make_switch(
            gain_.amp, tr("Amplifier"),
            tr("Adds %1 dB. Strong signals can destroy the amplifier.").arg(GainSettings::AMP_DB)),
        make_switch(gain_.antenna_power, tr("Antenna power"),
                    tr("Puts 3.3 V on the antenna port. Only for active antennas and "
                       "preamplifiers that need it.")));
}

QWidget* GainPanel::make_slider(int& target_db, int step_db, int maximum_db) {
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, maximum_db / step_db);
    slider->setPageStep(1);
    slider->setValue(target_db / step_db);

    auto* value = new QLabel(decibels(target_db));
    value->setFont(figure_font());
    value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    value->setMinimumWidth(value->fontMetrics().horizontalAdvance(decibels(88)));

    connect(slider, &QSlider::valueChanged, this, [this, &target_db, step_db, value](int steps) {
        target_db = steps * step_db;
        value->setText(decibels(target_db));
        notify();
    });

    return join({slider, value});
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
    total_->setText(decibels(gain_.total_db()));
    emit gain_changed(gain_);
}

} // namespace specan::ui
