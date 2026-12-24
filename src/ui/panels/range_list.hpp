#pragma once

#include <QVBoxLayout>
#include <QWidget>
#include <vector>

#include "core/plan/sweep_config.hpp"

namespace specan::ui {

// Edits the frequency ranges of a sweep, one line per range.
class RangeList final : public QWidget {
    Q_OBJECT

  public:
    explicit RangeList(std::vector<FrequencyRange> ranges, QWidget* parent = nullptr);

    [[nodiscard]] const std::vector<FrequencyRange>& ranges() const noexcept {
        return ranges_;
    }
    void set_ranges(std::vector<FrequencyRange> ranges);

    [[nodiscard]] static int height_of_lines(int count);

  signals:
    void ranges_changed();

  private:
    void rebuild();
    void add_line(std::size_t index);

    std::vector<FrequencyRange> ranges_;
    QVBoxLayout* lines_;
};

} // namespace specan::ui
