#include "display/trace_set.hpp"

#include <algorithm>

#include "core/dsp/kernels.hpp"

namespace specan {

void TraceSet::resize(std::size_t bin_count) {
    bin_count_ = bin_count;
    averaged_sweeps_ = 0;
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        traces_[n].assign(selection_[n] ? bin_count : 0, 0.0F);
    }
}

void TraceSet::select(const TraceSelection& selection) {
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        if (selection[n] != selection_[n]) {
            traces_[n].assign(selection[n] ? bin_count_ : 0, 0.0F);
        }
    }
    selection_ = selection;
}

void TraceSet::set_average_length(std::uint32_t sweeps) noexcept {
    average_length_ = std::max(sweeps, 1U);
}

void TraceSet::update(std::size_t first_bin, std::span<const float> power) {
    const auto target = [&](TraceKind kind) {
        return std::span(traces_[static_cast<std::size_t>(kind)]).subspan(first_bin, power.size());
    };

    if (is_selected(TraceKind::live)) {
        std::ranges::copy(power, target(TraceKind::live).begin());
    }
    if (is_selected(TraceKind::average)) {
        const std::uint32_t length = std::min(averaged_sweeps_ + 1, average_length_);
        kernels::blend(power, 1.0F / static_cast<float>(length), target(TraceKind::average));
    }
    if (is_selected(TraceKind::max_hold)) {
        kernels::raise_to_max(power, target(TraceKind::max_hold));
    }
    if (is_selected(TraceKind::min_hold)) {
        kernels::lower_to_min(power, target(TraceKind::min_hold));
    }
}

void TraceSet::end_sweep() noexcept {
    averaged_sweeps_ = std::min(averaged_sweeps_ + 1, average_length_);
}

void TraceSet::restart() {
    averaged_sweeps_ = 0;
    for (const TraceKind kind : {TraceKind::average, TraceKind::max_hold, TraceKind::min_hold}) {
        std::ranges::fill(traces_[static_cast<std::size_t>(kind)], 0.0F);
    }
}

} // namespace specan
