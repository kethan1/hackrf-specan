#include "ui/panels/gain_panel.hpp"

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QSlider>

namespace specan::ui {
namespace {

QString decibels(int value) {
    return QObject::tr("%1 dB").arg(value);
}

} // namespace

GainPanel::GainPanel(const GainSettings& gain, QWidget* parent)
    : QGroupBox(tr("Gain"), parent), gain_(gain), total_(new QLabel(decibels(gain.total_db()))) {
    auto* form = new QFormLayout(this);
    form->addRow(tr("LNA"),
                 make_slider(gain_.lna_db, GainSettings::LNA_STEP_DB, GainSettings::LNA_MAX_DB));
    form->addRow(tr("VGA"),
                 make_slider(gain_.vga_db, GainSettings::VGA_STEP_DB, GainSettings::VGA_MAX_DB));
    form->addRow(make_switch(gain_.amp, tr("Amplifier, +%1 dB").arg(GainSettings::AMP_DB),
                             tr("Strong signals can destroy the amplifier.")));
    form->addRow(make_switch(gain_.antenna_power, tr("Antenna power, 3.3 V"),
                             tr("Only for active antennas and preamplifiers that need it.")));
    form->addRow(tr("Total"), total_);
}

QWidget* GainPanel::make_slider(int& target_db, int step_db, int maximum_db) {
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, maximum_db / step_db);
    slider->setPageStep(1);
    slider->setValue(target_db / step_db);

    auto* value = new QLabel(decibels(target_db));
    value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    value->setMinimumWidth(value->fontMetrics().horizontalAdvance(decibels(88)));

    connect(slider, &QSlider::valueChanged, this, [this, &target_db, step_db, value](int steps) {
        target_db = steps * step_db;
        value->setText(decibels(target_db));
        notify();
    });

    auto* line = new QWidget;
    auto* layout = new QHBoxLayout(line);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(slider, 1);
    layout->addWidget(value);
    return line;
}

QWidget* GainPanel::make_switch(bool& target, const QString& text, const QString& hint) {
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
