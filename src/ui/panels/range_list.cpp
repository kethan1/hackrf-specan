#include "ui/panels/range_list.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <utility>

#include "ui/panels/frequency_edit.hpp"

namespace specan::ui {

RangeList::RangeList(std::vector<FrequencyRange> ranges, QWidget* parent)
    : QWidget(parent), ranges_(std::move(ranges)), lines_(new QVBoxLayout(this)) {
    lines_->setContentsMargins(0, 0, 0, 0);
    lines_->setSpacing(4);
    rebuild();
}

void RangeList::set_ranges(std::vector<FrequencyRange> ranges) {
    if (ranges != ranges_) {
        ranges_ = std::move(ranges);
        rebuild();
        emit ranges_changed();
    }
}

void RangeList::rebuild() {
    while (QLayoutItem* item = lines_->takeAt(0)) {
        // Not deleted at once, since the line may hold the button that was just clicked.
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    for (std::size_t index = 0; index < ranges_.size(); ++index) {
        add_line(index);
    }
}

void RangeList::add_line(std::size_t index) {
    auto* line = new QWidget(this);
    auto* layout = new QHBoxLayout(line);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto* start = new FrequencyEdit(ranges_[index].start_hz);
    auto* stop = new FrequencyEdit(ranges_[index].stop_hz);
    start->setAccessibleName(tr("Start frequency"));
    stop->setAccessibleName(tr("Stop frequency"));
    connect(start, &FrequencyEdit::frequency_changed, this, [this, index, start] {
        ranges_[index].start_hz = start->frequency_hz();
        emit ranges_changed();
    });
    connect(stop, &FrequencyEdit::frequency_changed, this, [this, index, stop] {
        ranges_[index].stop_hz = stop->frequency_hz();
        emit ranges_changed();
    });

    auto* remove = new QToolButton;
    remove->setText(QStringLiteral("×"));
    remove->setToolTip(tr("Remove this range"));
    remove->setEnabled(ranges_.size() > 1);
    connect(remove, &QToolButton::clicked, this, [this, index] {
        std::vector<FrequencyRange> remaining = ranges_;
        remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(index));
        set_ranges(std::move(remaining));
    });

    layout->addWidget(start, 1);
    layout->addWidget(new QLabel(QStringLiteral("–")));
    layout->addWidget(stop, 1);
    layout->addWidget(remove);
    lines_->addWidget(line);
}

} // namespace specan::ui
