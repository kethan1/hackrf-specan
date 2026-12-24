#include "ui/panels/display_panel.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <cmath>

namespace specan::ui {
namespace {

constexpr int SMALLEST_LEVEL_SPAN_DB = 10;

QPixmap color_swatch(const QColor& color) {
    QPixmap pixmap(10, 10);
    pixmap.fill(color);
    return pixmap;
}

} // namespace

DisplayPanel::DisplayPanel(Settings& settings, QWidget* parent)
    : QGroupBox(tr("Display"), parent), settings_(settings) {
    auto* form = new QFormLayout(this);
    form->addRow(make_traces());

    auto* average = new QSpinBox;
    average->setRange(1, 10'000);
    average->setSuffix(tr(" sweeps"));
    average->setValue(static_cast<int>(settings_.average_length));
    connect(average, &QSpinBox::valueChanged, this, [this](int sweeps) {
        settings_.average_length = static_cast<std::uint32_t>(sweeps);
        emit settings_changed();
    });
    form->addRow(tr("Average over"), average);

    auto* peaks = new QCheckBox(tr("Label peaks"));
    peaks->setChecked(settings_.show_peaks);
    connect(peaks, &QCheckBox::toggled, this, [this](bool checked) {
        settings_.show_peaks = checked;
        emit settings_changed();
    });
    form->addRow(peaks);

    form->addRow(tr("Levels"), make_levels());

    auto* palette = new QComboBox;
    for (const Palette choice : PALETTES) {
        palette->addItem(palette_name(choice));
    }
    palette->setCurrentIndex(static_cast<int>(settings_.palette));
    connect(palette, &QComboBox::activated, this, [this](int index) {
        settings_.palette = PALETTES[static_cast<std::size_t>(index)];
        emit settings_changed();
    });
    form->addRow(tr("Colors"), palette);

    auto* speed = new QSpinBox;
    speed->setRange(1, 60);
    speed->setSuffix(tr(" rows/s"));
    speed->setValue(static_cast<int>(std::lround(settings_.waterfall_rows_per_second)));
    connect(speed, &QSpinBox::valueChanged, this, [this](int rows) {
        settings_.waterfall_rows_per_second = rows;
        emit settings_changed();
    });
    form->addRow(tr("Waterfall"), speed);
}

QWidget* DisplayPanel::make_traces() {
    auto* traces = new QWidget;
    auto* grid = new QGridLayout(traces);
    grid->setContentsMargins(0, 0, 0, 0);

    const std::array names{tr("Live"), tr("Average"), tr("Max hold"), tr("Min hold")};
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        auto* box = new QCheckBox(names[n]);
        box->setIcon(color_swatch(colors::trace(static_cast<TraceKind>(n))));
        box->setChecked(settings_.traces[n]);
        connect(box, &QCheckBox::toggled, this, [this, n](bool checked) {
            settings_.traces[n] = checked;
            emit settings_changed();
        });
        grid->addWidget(box, static_cast<int>(n / 2), static_cast<int>(n % 2));
    }

    auto* restart = new QPushButton(tr("Restart averages and holds"));
    connect(restart, &QPushButton::clicked, this, &DisplayPanel::restart_requested);
    grid->addWidget(restart, 2, 0, 1, 2);
    return traces;
}

QSpinBox* DisplayPanel::make_level_box() {
    auto* box = new QSpinBox;
    box->setRange(-200, 50);
    box->setSingleStep(5);
    connect(box, &QSpinBox::valueChanged, this, [this] {
        const LevelRange levels{double(bottom_->value()), double(top_->value())};
        if (levels.top_db - levels.bottom_db >= SMALLEST_LEVEL_SPAN_DB) {
            settings_.levels = levels;
            emit settings_changed();
        }
    });
    return box;
}

QWidget* DisplayPanel::make_levels() {
    bottom_ = make_level_box();
    top_ = make_level_box();
    set_levels(settings_.levels);

    auto* fit = new QPushButton(tr("Fit"));
    fit->setToolTip(tr("Fits the levels to the spectrum on the screen."));
    connect(fit, &QPushButton::clicked, this, &DisplayPanel::auto_scale_requested);

    auto* levels = new QWidget;
    auto* layout = new QHBoxLayout(levels);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(bottom_, 1);
    layout->addWidget(new QLabel(QStringLiteral("–")));
    layout->addWidget(top_, 1);
    layout->addWidget(new QLabel(tr("dB")));
    layout->addWidget(fit);
    return levels;
}

void DisplayPanel::set_levels(const LevelRange& levels) {
    const QSignalBlocker bottom_blocker(bottom_);
    const QSignalBlocker top_blocker(top_);
    bottom_->setValue(static_cast<int>(std::lround(levels.bottom_db)));
    top_->setValue(static_cast<int>(std::lround(levels.top_db)));
}

} // namespace specan::ui
