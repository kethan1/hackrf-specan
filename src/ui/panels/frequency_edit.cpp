#include "ui/panels/frequency_edit.hpp"

#include <cmath>

#include "core/text/frequency_text.hpp"
#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

constexpr double HIGHEST_HZ = 100e9;

} // namespace

FrequencyEdit::FrequencyEdit(std::uint64_t frequency_hz, QWidget* parent)
    : QLineEdit(parent), frequency_hz_(frequency_hz) {
    setAlignment(Qt::AlignRight);
    setFont(figure_font());
    setToolTip(tr("In MHz, or with a unit: 2.4G, 433.92M, 500k"));
    show_frequency();
    connect(this, &QLineEdit::editingFinished, this, &FrequencyEdit::accept_text);
}

void FrequencyEdit::accept_text() {
    const auto value = parse_frequency(text().toStdString(), 1e6);
    const std::uint64_t previous = frequency_hz_;
    if (value && *value <= HIGHEST_HZ) {
        frequency_hz_ = static_cast<std::uint64_t>(std::llround(*value));
    }
    show_frequency();
    if (frequency_hz_ != previous) {
        emit frequency_changed();
    }
}

void FrequencyEdit::show_frequency() {
    setText(QString::fromStdString(format_frequency(static_cast<double>(frequency_hz_), 9)));
}

} // namespace specan::ui
