#include "core/plan/sweep_plan.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/plan/radio_timing.hpp"

namespace specan {
namespace {

constexpr std::uint64_t MHZ = 1'000'000;

// A block loses its first samples to the header, so an FFT cannot span all of it.
constexpr std::uint32_t MAX_SWEEP_FFT = 8'000;
constexpr std::uint32_t MAX_REALTIME_FFT = 40'000;
constexpr std::uint32_t MIN_FFT = 16;

// Every quarter and eighth of the baseband has to be a whole number of bins.
constexpr std::uint32_t FFT_GRANULARITY = 8;
// So does every MHz that the tuner is shifted by, in units of this many MHz.
constexpr std::uint32_t SHIFTED_FFT_GRANULARITY = 40;

// The shift that left the fewest spurs of a HackRF One r10 in place, out of 2 to 13 MHz.
constexpr std::uint32_t TUNER_SHIFT_MHZ = 8;

// Flicker noise raises the floor next to the center frequency. Narrow ranges fit beside it.
constexpr std::uint64_t DC_CLEARANCE_HZ = 500'000;
constexpr std::uint64_t MAX_OFFSET_SPAN_HZ = radio::BASEBAND_FILTER_HZ / 2 - DC_CLEARANCE_HZ;

struct MhzRange {
    std::uint32_t start;
    std::uint32_t stop;
};

bool has_only_small_factors(std::uint32_t value) {
    for (const std::uint32_t factor : {2U, 3U, 5U}) {
        while (value % factor == 0) {
            value /= factor;
        }
    }
    return value == 1;
}

// FFTW is up to 20 times slower for sizes with a large prime factor.
std::uint32_t choose_fft_size(double bin_width_hz, std::uint32_t largest,
                              std::uint32_t granularity) {
    const double wanted = std::ceil(radio::SAMPLE_RATE_HZ / bin_width_hz - 1e-6);
    auto size = static_cast<std::uint32_t>(std::clamp(wanted, double{MIN_FFT}, double(largest)));

    size = (size + granularity - 1) / granularity * granularity;
    while (!has_only_small_factors(size)) {
        size += granularity;
    }
    return size;
}

void validate(const SweepConfig& config) {
    if (config.ranges.empty()) {
        throw PlanError("Add at least one frequency range.");
    }
    if (!(config.bin_width_hz > 0)) {
        throw PlanError("The bin width has to be positive.");
    }
    if (config.dwell_blocks == 0) {
        throw PlanError("The dwell has to be at least one block.");
    }
    for (const FrequencyRange& range : config.ranges) {
        if (range.start_hz >= range.stop_hz) {
            throw PlanError("A range has to stop above the frequency it starts at.");
        }
        if (range.stop_hz > radio::MAX_FREQUENCY_MHZ * MHZ) {
            throw PlanError("The HackRF tunes up to " + std::to_string(radio::MAX_FREQUENCY_MHZ) +
                            " MHz.");
        }
    }
}

// The firmware only takes whole MHz and always completes the step it is in.
MhzRange align_to_step(const FrequencyRange& range, std::uint32_t step_mhz) {
    const auto start = static_cast<std::uint32_t>(range.start_hz / MHZ);
    const auto stop = static_cast<std::uint32_t>((range.stop_hz + MHZ - 1) / MHZ);
    const std::uint32_t length = (stop - start + step_mhz - 1) / step_mhz * step_mhz;

    const std::uint32_t last_start = radio::MAX_FREQUENCY_MHZ - length;
    const std::uint32_t aligned_start = std::min(start, last_start);
    return {aligned_start, aligned_start + length};
}

std::vector<MhzRange> merge_ranges(std::vector<FrequencyRange> ranges, std::uint32_t step_mhz) {
    std::ranges::sort(ranges, {}, &FrequencyRange::start_hz);

    std::vector<FrequencyRange> merged;
    for (const FrequencyRange& range : ranges) {
        if (!merged.empty() &&
            range.start_hz <= align_to_step(merged.back(), step_mhz).stop * MHZ) {
            merged.back().stop_hz = std::max(merged.back().stop_hz, range.stop_hz);
        } else {
            merged.push_back(range);
        }
    }

    std::vector<MhzRange> aligned;
    for (const FrequencyRange& range : merged) {
        aligned.push_back(align_to_step(range, step_mhz));
    }
    return aligned;
}

SweepPlan make_common_plan(const SweepConfig& config, std::uint32_t largest_fft) {
    SweepPlan plan{};
    plan.fft_size =
        choose_fft_size(config.bin_width_hz, largest_fft,
                        config.reject_spurs ? SHIFTED_FFT_GRANULARITY : FFT_GRANULARITY);
    plan.bin_width_hz = double{radio::SAMPLE_RATE_HZ} / plan.fft_size;
    plan.dwell_blocks = config.dwell_blocks;
    plan.carrier_half_width = static_cast<std::uint32_t>(main_lobe_half_width(config.window));
    plan.window = config.window;
    plan.detector = config.detector;
    return plan;
}

// The part of a run of FFT bins that lies in a band, if the run starts `offset` bins into it.
BinSlice clip_to_band(const Band& band, std::uint32_t fft_bin, std::int64_t offset,
                      std::uint32_t count) {
    const std::int64_t first = std::max<std::int64_t>(offset, 0);
    const std::int64_t last = std::min<std::int64_t>(offset + count, band.bin_count);
    if (first >= last) {
        return {};
    }
    return {.fft_bin = fft_bin + static_cast<std::uint32_t>(first - offset),
            .first_bin = band.first_bin + static_cast<std::uint32_t>(first),
            .count = static_cast<std::uint32_t>(last - first)};
}

// Two tunings 5 MHz apart, each keeping the 5 MHz on either side of the middle of its baseband,
// tile 20 MHz without gaps.
void add_clean_step(SweepPlan& plan, const Band& band, std::uint64_t start_hz,
                    std::int64_t offset) {
    const std::uint32_t quarter = plan.fft_size / 4;
    const std::uint32_t lower = plan.fft_size / 8 * 5;
    const std::uint32_t upper = plan.fft_size / 8;

    for (const std::uint32_t half : {0U, 1U}) {
        const std::int64_t first = offset + half * quarter;
        plan.tunings.push_back({
            .frequency_hz = start_hz + half * radio::SAMPLE_RATE_HZ / 4,
            .slices = {clip_to_band(band, lower, first, quarter),
                       clip_to_band(band, upper, first + 2 * quarter, quarter)},
        });
    }
}

void add_fast_step(SweepPlan& plan, const Band& band, std::uint64_t start_hz, std::int64_t offset) {
    const std::uint32_t half = plan.fft_size / 8 * 3;

    plan.tunings.push_back({
        .frequency_hz = start_hz,
        .slices = {clip_to_band(band, plan.fft_size - half, offset, half),
                   clip_to_band(band, 0, offset + half, half)},
    });
}

// Covers a range from another starting point, so that the tuner stops at other frequencies.
MhzRange shift_tuner(const MhzRange& range, std::uint32_t step_mhz) {
    MhzRange shifted = range;
    shifted.start = range.start >= TUNER_SHIFT_MHZ ? range.start - TUNER_SHIFT_MHZ
                                                   : range.start + TUNER_SHIFT_MHZ;
    shifted.stop = shifted.start;
    while (shifted.stop < range.stop && shifted.stop + step_mhz <= radio::MAX_FREQUENCY_MHZ) {
        shifted.stop += step_mhz;
    }
    return shifted;
}

SweepPlan make_hopping_plan(const SweepConfig& config) {
    const bool clean = config.style == SweepStyle::clean;
    const std::uint32_t step_hz = clean ? radio::SAMPLE_RATE_HZ : radio::BASEBAND_FILTER_HZ;
    const auto step_mhz = static_cast<std::uint32_t>(step_hz / MHZ);
    const std::vector<MhzRange> ranges = merge_ranges(config.ranges, step_mhz);

    const std::size_t range_limit = radio::SWEEP_RANGE_LIMIT / (config.reject_spurs ? 2 : 1);
    if (ranges.size() > range_limit) {
        throw PlanError("The HackRF sweeps at most " + std::to_string(range_limit) +
                        (config.reject_spurs ? " separate ranges while it rejects spurs."
                                             : " separate ranges."));
    }

    SweepPlan plan = make_common_plan(config, MAX_SWEEP_FFT);
    const auto to_bins = [&plan](std::uint32_t mhz) {
        return static_cast<std::uint32_t>(mhz * MHZ * plan.fft_size / radio::SAMPLE_RATE_HZ);
    };
    for (const MhzRange& range : ranges) {
        const std::uint32_t bins = to_bins(range.stop - range.start);
        plan.bands.push_back({static_cast<double>(range.start * MHZ), plan.bin_count, bins});
        plan.bin_count += bins;
    }

    plan.hops = HopSequence{
        .ranges = {},
        .step_width_hz = step_hz,
        .lo_offset_hz = radio::BASEBAND_FILTER_HZ / 2,
        .interleaved = clean,
    };
    const auto add_sweep = [&](bool shifted) {
        for (std::size_t n = 0; n < ranges.size(); ++n) {
            const MhzRange tuned = shifted ? shift_tuner(ranges[n], step_mhz) : ranges[n];
            plan.hops->ranges.push_back(
                {static_cast<std::uint16_t>(tuned.start), static_cast<std::uint16_t>(tuned.stop)});
            for (std::uint32_t mhz = tuned.start; mhz < tuned.stop; mhz += step_mhz) {
                const std::int64_t offset = mhz >= ranges[n].start
                                                ? std::int64_t{to_bins(mhz - ranges[n].start)}
                                                : -std::int64_t{to_bins(ranges[n].start - mhz)};
                clean ? add_clean_step(plan, plan.bands[n], mhz * MHZ, offset)
                      : add_fast_step(plan, plan.bands[n], mhz * MHZ, offset);
            }
        }
        plan.tunings.back().completes_sweep = true;
    };
    add_sweep(false);
    if (config.reject_spurs) {
        add_sweep(true);
    }
    return plan;
}

SweepPlan make_realtime_plan(const SweepConfig& config) {
    const FrequencyRange& range = config.ranges.front();
    const std::uint64_t span = range.stop_hz - range.start_hz;
    const bool beside_dc = span <= MAX_OFFSET_SPAN_HZ;

    SweepPlan plan = make_common_plan(config, MAX_REALTIME_FFT);
    plan.center_hz = beside_dc ? range.stop_hz + DC_CLEARANCE_HZ : range.start_hz + span / 2;

    const double offset = static_cast<double>(range.start_hz) - static_cast<double>(plan.center_hz);
    const auto first = static_cast<std::int64_t>(std::llround(offset / plan.bin_width_hz));
    const auto count =
        static_cast<std::uint32_t>(std::llround(static_cast<double>(span) / plan.bin_width_hz) + 1);

    const auto below_dc = std::min(count, static_cast<std::uint32_t>(-first));
    const auto wrapped = static_cast<std::uint32_t>(first + plan.fft_size);

    Tuning tuning{.frequency_hz = plan.center_hz, .slices = {}, .completes_sweep = true};
    tuning.slices[0] = {wrapped, 0, below_dc};
    if (count > below_dc) {
        tuning.slices[1] = {0, below_dc, count - below_dc};
    }

    plan.bin_count = count;
    plan.bands = {
        {static_cast<double>(plan.center_hz) + static_cast<double>(first) * plan.bin_width_hz, 0,
         count}};
    plan.tunings = {tuning};
    return plan;
}

bool fits_passband(const SweepConfig& config) {
    return config.ranges.size() == 1 &&
           config.ranges.front().stop_hz - config.ranges.front().start_hz <=
               radio::BASEBAND_FILTER_HZ;
}

} // namespace

double SweepPlan::sweep_seconds() const noexcept {
    const std::uint32_t blocks = is_realtime() ? 1 : 1 + radio::DISCARDED_BLOCKS;
    const auto sweeps = std::ranges::count(tunings, true, &Tuning::completes_sweep);
    const double samples = static_cast<double>(tunings.size()) / static_cast<double>(sweeps) *
                           dwell_blocks * blocks * static_cast<double>(radio::BLOCK_SAMPLES);
    return std::max(samples, double(fft_size)) / radio::SAMPLE_RATE_HZ;
}

SweepPlan make_sweep_plan(const SweepConfig& config) {
    validate(config);
    return config.prefer_realtime && fits_passband(config) ? make_realtime_plan(config)
                                                           : make_hopping_plan(config);
}

} // namespace specan
