#include "ui/panels/section.hpp"

#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

#include "ui/theme/colors.hpp"
#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

constexpr int MARGIN = 16;
constexpr int HEADER_HEIGHT = 24;
constexpr int HEADER_GAP = 8;
constexpr int ROW_HEIGHT = 24;
constexpr int ROW_GAP = 4;
constexpr int COLUMN_GAP = 8;
constexpr int LABEL_WIDTH = 88;

} // namespace

Section::Section(const QString& title, QWidget* parent)
    : QWidget(parent), header_(new QHBoxLayout), rows_(new QFormLayout) {
    auto* heading = new QLabel(title);
    heading->setFont(heading_font());
    heading->setFixedHeight(HEADER_HEIGHT);
    header_->addWidget(heading, 1);

    rows_->setVerticalSpacing(ROW_GAP);
    rows_->setHorizontalSpacing(COLUMN_GAP);
    rows_->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(MARGIN, MARGIN - HEADER_GAP / 2, MARGIN, MARGIN - HEADER_GAP / 2);
    layout->setSpacing(HEADER_GAP);
    layout->addLayout(header_);
    layout->addLayout(rows_);
}

void Section::set_header_widget(QWidget* widget) {
    header_->addWidget(widget);
}

void Section::add_row(const QString& label, QWidget* widget) {
    auto* text = new QLabel(label);
    text->setMinimumWidth(LABEL_WIDTH);
    text->setBuddy(widget);
    QPalette palette = text->palette();
    palette.setColor(QPalette::Active, QPalette::WindowText, colors::SECONDARY_TEXT);
    palette.setColor(QPalette::Inactive, QPalette::WindowText, colors::SECONDARY_TEXT);
    text->setPalette(palette);
    widget->setMinimumHeight(ROW_HEIGHT);
    rows_->addRow(text, widget);
}

void Section::add_row(QWidget* widget) {
    rows_->addRow(widget);
}

void Section::add_row(QWidget* left, QWidget* right) {
    auto* pair = new QWidget;
    auto* layout = new QHBoxLayout(pair);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(COLUMN_GAP);
    layout->addWidget(left, 1);
    layout->addWidget(right, 1);
    // Equal shares, whatever the widgets would like.
    left->setMinimumWidth(1);
    right->setMinimumWidth(1);
    pair->setMinimumHeight(ROW_HEIGHT);
    rows_->addRow(pair);
}

void Section::paintEvent(QPaintEvent* /*event*/) {
    if (y() > 0) {
        QPainter(this).fillRect(0, 0, width(), 1, colors::HAIRLINE);
    }
}

QWidget* join(std::initializer_list<QWidget*> widgets) {
    auto* line = new QWidget;
    auto* layout = new QHBoxLayout(line);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(COLUMN_GAP);
    for (QWidget* widget : widgets) {
        layout->addWidget(widget, layout->isEmpty() ? 1 : 0);
    }
    return line;
}

} // namespace specan::ui
