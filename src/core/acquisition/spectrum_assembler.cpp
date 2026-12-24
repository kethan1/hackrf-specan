#include "core/acquisition/spectrum_assembler.hpp"

#include <algorithm>
#include <utility>

#include "core/acquisition/sweep_block.hpp"
#include "core/dsp/kernels.hpp"

namespace specan {

SpectrumAssembler::SpectrumAssembler(std::shared_ptr<const SweepPlan> plan,
                                     SpectrumConsumer& consumer)
    : plan_(std::move(plan)), consumer_(consumer),
      welch_(plan_->fft_size, plan_->window, plan_->detector),
      segments_per_update_(
          std::max<std::size_t>(1, plan_->dwell_blocks * radio::BLOCK_SAMPLES / welch_.hop())),
      scratch_(plan_->fft_size) {}

void SpectrumAssembler::consume(std::span<const std::byte> transfer) {
    if (plan_->is_realtime()) {
        consume_stream(as_samples(transfer));
    } else {
        consume_sweep(transfer);
    }
}

AcquisitionStats SpectrumAssembler::take_stats() noexcept {
    return std::exchange(stats_, {});
}

void SpectrumAssembler::consume_sweep(std::span<const std::byte> transfer) {
    for (; transfer.size() >= radio::BLOCK_BYTES; transfer = transfer.subspan(radio::BLOCK_BYTES)) {
        const auto block = SweepBlock::parse(transfer.first<radio::BLOCK_BYTES>());
        const auto tuning = block ? find_tuning(block->frequency_hz) : std::nullopt;
        if (!tuning) {
            ++stats_.invalid_blocks;
            continue;
        }
        if (*tuning != tuning_) {
            resynchronise(*tuning);
        }

        stats_.peak_magnitude =
            std::max(stats_.peak_magnitude, kernels::peak_magnitude(block->samples));
        welch_.accumulate(block->samples);
        if (++blocks_ == plan_->dwell_blocks) {
            finish_tuning();
        }
    }
}

void SpectrumAssembler::consume_stream(std::span<const IqSample> samples) {
    stats_.peak_magnitude = std::max(stats_.peak_magnitude, kernels::peak_magnitude(samples));

    pending_.insert(pending_.end(), samples.begin(), samples.end());
    std::span<const IqSample> remaining(pending_);

    while (remaining.size() >= plan_->fft_size) {
        const std::size_t missing_segments = segments_per_update_ - welch_.segments();
        const std::size_t wanted = plan_->fft_size + (missing_segments - 1) * welch_.hop();

        const std::size_t used =
            welch_.accumulate(remaining.first(std::min(wanted, remaining.size())));
        remaining = remaining.subspan(used);
        if (welch_.segments() == segments_per_update_) {
            finish_tuning();
        }
    }
    pending_.erase(pending_.begin(), pending_.end() - std::ssize(remaining));
}

std::optional<std::size_t> SpectrumAssembler::find_tuning(std::uint64_t frequency_hz) const {
    const std::vector<Tuning>& tunings = plan_->tunings;
    if (tunings[tuning_].frequency_hz == frequency_hz) {
        return tuning_;
    }

    const auto found = std::ranges::lower_bound(tunings, frequency_hz, {}, &Tuning::frequency_hz);
    if (found == tunings.end() || found->frequency_hz != frequency_hz) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - tunings.begin());
}

void SpectrumAssembler::resynchronise(std::size_t tuning) {
    const std::size_t count = plan_->tunings.size();
    stats_.missed_tunings += (tuning + count - tuning_) % count;

    if (tuning < tuning_) {
        finish_sweep();
    }
    tuning_ = tuning;
    blocks_ = 0;
    welch_.reset();
}

void SpectrumAssembler::finish_tuning() {
    const Tuning& tuning = plan_->tunings[tuning_];

    std::size_t filled = 0;
    for (const BinSlice& slice : tuning.slices) {
        kernels::scale(welch_.power().subspan(slice.fft_bin, slice.count), welch_.scale(),
                       std::span(scratch_).subspan(filled, slice.count));
        filled += slice.count;
    }
    if (tuning.dc_bin) {
        bridge_dc_spike(std::span(scratch_).first(filled),
                        *tuning.dc_bin - tuning.slices.front().first_bin);
    }

    std::size_t offset = 0;
    for (const BinSlice& slice : tuning.slices) {
        if (slice.count > 0) {
            consumer_.update(slice.first_bin, std::span(scratch_).subspan(offset, slice.count));
        }
        offset += slice.count;
    }

    welch_.reset();
    blocks_ = 0;
    if (++tuning_ == plan_->tunings.size()) {
        tuning_ = 0;
        finish_sweep();
    }
}

void SpectrumAssembler::finish_sweep() {
    ++stats_.sweeps;
    consumer_.end_sweep();
}

// The receiver's DC offset looks like a carrier at the centre frequency.
void SpectrumAssembler::bridge_dc_spike(std::span<float> power, std::size_t center) const {
    const std::size_t reach = main_lobe_half_width(plan_->window) + 1;
    if (center < reach || center + reach >= power.size()) {
        return;
    }

    const std::size_t left = center - reach;
    const std::size_t right = center + reach;
    const float step = (power[right] - power[left]) / static_cast<float>(right - left);
    for (std::size_t n = left + 1; n < right; ++n) {
        power[n] = power[left] + step * static_cast<float>(n - left);
    }
}

} // namespace specan
