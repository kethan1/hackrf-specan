#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace specan {

enum class TraceKind : std::uint8_t {
    live,
    average,
    max_hold,
    min_hold,
};
inline constexpr std::size_t TRACE_KINDS = 4;

using TraceSelection = std::array<bool, TRACE_KINDS>;

// Keeps every selected trace at full resolution, in linear power. Bins without data are zero.
class TraceSet {
  public:
    void resize(std::size_t bin_count);
    void select(const TraceSelection& selection);
    void set_average_length(std::uint32_t sweeps) noexcept;

    void update(std::size_t first_bin, std::span<const float> power);
    void end_sweep() noexcept;
    // Starts averages and holds over, but keeps the live trace.
    void restart();

    [[nodiscard]] bool is_selected(TraceKind kind) const noexcept {
        return selection_[static_cast<std::size_t>(kind)];
    }
    [[nodiscard]] std::span<const float> power(TraceKind kind) const noexcept {
        return traces_[static_cast<std::size_t>(kind)];
    }

  private:
    std::size_t bin_count_ = 0;
    TraceSelection selection_{true};
    std::array<std::vector<float>, TRACE_KINDS> traces_;
    std::uint32_t average_length_ = 16;
    std::uint32_t averaged_sweeps_ = 0;
};

} // namespace specan
