#pragma once

#include <QLineEdit>
#include <cstdint>

namespace specan::ui {

// A field for a frequency that takes "2.4G" as well as plain MHz.
class FrequencyEdit final : public QLineEdit {
    Q_OBJECT

  public:
    explicit FrequencyEdit(std::uint64_t frequency_hz, QWidget* parent = nullptr);

    [[nodiscard]] std::uint64_t frequency_hz() const noexcept {
        return frequency_hz_;
    }

  signals:
    void frequency_changed();

  private:
    void accept_text();
    void show_frequency();

    std::uint64_t frequency_hz_;
};

} // namespace specan::ui
