#pragma once

namespace specan {

struct GainSettings {
    static constexpr int LNA_MAX_DB = 40;
    static constexpr int LNA_STEP_DB = 8;
    static constexpr int VGA_MAX_DB = 62;
    static constexpr int VGA_STEP_DB = 2;
    static constexpr int AMP_DB = 14;

    int lna_db = 32;
    int vga_db = 14;
    bool amp = false;
    bool antenna_power = false;

    [[nodiscard]] constexpr int total_db() const noexcept {
        return lna_db + vga_db + (amp ? AMP_DB : 0);
    }

    // The nearest setting at or below this one that the hardware supports.
    [[nodiscard]] GainSettings supported() const noexcept;

    friend bool operator==(const GainSettings&, const GainSettings&) = default;
};

} // namespace specan
