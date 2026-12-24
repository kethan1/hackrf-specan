#pragma once

namespace specan::ui {

struct LevelRange {
    double bottom_db = -110.0;
    double top_db = 0.0;

    friend bool operator==(const LevelRange&, const LevelRange&) = default;
};

} // namespace specan::ui
