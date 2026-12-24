#pragma once

namespace specan::ui {

struct LevelRange {
    double bottom_db = -100.0;
    double top_db = -10.0;

    friend bool operator==(const LevelRange&, const LevelRange&) = default;
};

} // namespace specan::ui
