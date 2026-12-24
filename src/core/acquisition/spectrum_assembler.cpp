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

void SpectrumAssembler::consume(std::span<const std::byte> transfer,
                                SpectrumConsumer::TimePoint arrival) {
    arrival_ = arrival;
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
            resynchronize(*tuning);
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

    const std::size_t samples_per_update =
        plan_->fft_size + (segments_per_update_ - 1) * welch_.hop();
    while (remaining.size() >= samples_per_update) {
        remaining = remaining.subspan(welch_.accumulate(remaining.first(samples_per_update)));
        finish_tuning();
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

void SpectrumAssembler::resynchronize(std::size_t tuning) {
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

    for (const BinSlice& slice : tuning.slices) {
        if (slice.count > 0) {
            const auto power = std::span(scratch_).first(slice.count);
            kernels::scale(welch_.power().subspan(slice.fft_bin, slice.count), welch_.scale(),
                           power);
            consumer_.update(slice.first_bin, power);
        }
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
    consumer_.end_sweep(arrival_);
}

} // namespace specan
