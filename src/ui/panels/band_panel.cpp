#include "ui/panels/band_panel.hpp"

#include <QComboBox>
#include <QGridLayout>
#include <algorithm>

#include "ui/theme/colors.hpp"
#include "ui/theme/icons.hpp"

namespace specan::ui {
namespace {

QString to_text(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QString describe(const ServiceBand& band) {
    return QObject::tr("%1, %2 – %3 MHz")
        .arg(to_text(band.name), QString::number(band.start_mhz, 'g', 7),
             QString::number(band.stop_mhz, 'g', 7));
}

BandSelection only(std::size_t category) {
    BandSelection selection{};
    selection[category] = true;
    return selection;
}

} // namespace

BandPanel::BandPanel(Region region, const BandSelection& selection, QWidget* parent)
    : Section(tr("Bands"), parent), region_(region), selection_(selection),
      scan_(new QPushButton(tr("Scan checked bands"))) {
    auto* regions = new QComboBox;
    regions->addItems({tr("United States"), tr("Europe")});
    regions->setCurrentIndex(static_cast<int>(region_));
    connect(regions, &QComboBox::activated, this, [this](int index) {
        region_ = static_cast<Region>(index);
        rebuild_menus();
        emit selection_changed();
    });
    set_header_widget(regions);

    auto* list = new QWidget;
    auto* lines = new QGridLayout(list);
    lines->setContentsMargins(0, 0, 0, 0);
    lines->setSpacing(0);
    lines->setColumnStretch(0, 1);
    for (std::size_t n = 0; n < BAND_CATEGORIES; ++n) {
        const auto category = static_cast<BandCategory>(n);
        const QString name = to_text(category_name(category));

        auto* box = new QCheckBox(name);
        box->setToolTip(tr("Mark these bands in the spectrum"));
        box->setChecked(selection_[n]);
        add_swatch(*box, colors::service(category).lighter(140));
        connect(box, &QCheckBox::toggled, this, [this, n](bool checked) {
            selection_[n] = checked;
            update_scan_button();
            emit selection_changed();
        });
        lines->addWidget(box, static_cast<int>(n), 0);

        single_bands_[n] = new QToolButton;
        single_bands_[n]->setIcon(make_icon(Icon::chevron_down, colors::MUTED_TEXT));
        single_bands_[n]->setAutoRaise(true);
        single_bands_[n]->setToolTip(tr("Scan a single band"));
        single_bands_[n]->setAccessibleName(tr("Scan %1").arg(name));
        single_bands_[n]->setPopupMode(QToolButton::InstantPopup);
        single_bands_[n]->setMenu(new QMenu(single_bands_[n]));
        lines->addWidget(single_bands_[n], static_cast<int>(n), 1);
    }
    add_row(list);

    connect(scan_, &QPushButton::clicked, this,
            [this] { emit scan_requested(to_ranges(find_bands(region_, selection_))); });
    add_row(scan_);

    rebuild_menus();
    update_scan_button();
}

void BandPanel::set_radio_available(bool available) {
    radio_is_available_ = available;
    for (QToolButton* button : single_bands_) {
        button->setEnabled(available);
    }
    update_scan_button();
}

void BandPanel::rebuild_menus() {
    for (std::size_t n = 0; n < BAND_CATEGORIES; ++n) {
        const std::vector<ServiceBand> bands = find_bands(region_, only(n));
        QMenu* menu = single_bands_[n]->menu();
        menu->clear();
        menu->addAction(tr("Scan all of these"), this,
                        [this, bands] { emit scan_requested(to_ranges(bands)); });
        menu->addSeparator();
        for (const ServiceBand& band : bands) {
            menu->addAction(describe(band), this,
                            [this, band] { emit scan_requested(to_ranges({&band, 1})); });
        }
    }
}

void BandPanel::update_scan_button() {
    scan_->setEnabled(radio_is_available_ &&
                      std::ranges::any_of(selection_, [](bool checked) { return checked; }));
}

} // namespace specan::ui
