#include "cli/sweep_printer.hpp"

#include <utility>

namespace specan::cli {

void SweepPrinter::begin(std::shared_ptr<const SpectrumLayout> layout) {
    layout_ = std::move(layout);
    if (options_.sweep.reject_spurs) {
        spur_filter_.emplace(*layout_);
    }
}

void SweepPrinter::update(std::uint32_t first_bin, std::span<const float> power) {
    if (spur_filter_) {
        power = spur_filter_->apply(first_bin, power);
    }
    if (options_.print_spectrum && !is_done()) {
        writer_.write(*layout_, first_bin, power, time_.value_or(std::chrono::system_clock::now()));
    }
}

void SweepPrinter::end_sweep(TimePoint /*time*/) {
    if (spur_filter_) {
        spur_filter_->end_sweep();
    }
    ++sweeps_;
}

} // namespace specan::cli
