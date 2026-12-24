#include "core/plan/sweep_plan.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

#include "core/plan/radio_timing.hpp"

namespace specan {
namespace {

constexpr std::uint64_t MHZ = 1'000'000;

// Every MHz and every eighth of the baseband has to be a whole number of bins.
constexpr std::uint32_t FFT_GRANULARITY = 40;

// A block loses its first samples to the header, so an FFT cannot span all of it.
constexpr std::uint32_t MAX_SWEEP_FFT = 8'000;
constexpr std::uint32_t MAX_REALTIME_FFT = 40'000;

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
std::uint32_t choose_fft_size(double bin_width_hz, std::uint32_t largest) {
    const double wanted = std::ceil(radio::SAMPLE_RATE_HZ / bin_width_hz - 1e-6);
    auto size =
        static_cast<std::uint32_t>(std::clamp(wanted, double{FFT_GRANULARITY}, double(largest)));

    size = (size + FFT_GRANULARITY - 1) / FFT_GRANULARITY * FFT_GRANULARITY;
    while (!has_only_small_factors(size)) {
        size += FFT_GRANULARITY;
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

// Rounds to whole MHz, sorts and joins what overlaps.
std::vector<MhzRange> find_bands(const std::vector<FrequencyRange>& ranges) {
    std::vector<MhzRange> rounded;
    for (const FrequencyRange& range : ranges) {
        rounded.push_back({static_cast<std::uint32_t>(range.start_hz / MHZ),
                           static_cast<std::uint32_t>((range.stop_hz + MHZ - 1) / MHZ)});
    }
    std::ranges::sort(rounded, {}, &MhzRange::start);

    std::vector<MhzRange> bands;
    for (const MhzRange& range : rounded) {
        if (!bands.empty() && range.start <= bands.back().stop) {
            bands.back().stop = std::max(bands.back().stop, range.stop);
        } else {
            bands.push_back(range);
        }
    }
    return bands;
}

// Finds at most `limit` ranges of whole steps that cover all bands. If there are more bands than
// that, the smallest gaps between them are swept as well.
std::vector<MhzRange> choose_hops(const std::vector<MhzRange>& bands, std::uint32_t step_mhz,
                                  std::size_t limit) {
    const auto swept_length = [step_mhz](const MhzRange& range) {
        return (range.stop - range.start + step_mhz - 1) / step_mhz * step_mhz;
    };

    std::vector<MhzRange> hops = bands;
    while (hops.size() > 1) {
        std::size_t narrowest = 0;
        std::int64_t narrowest_gap = std::numeric_limits<std::int64_t>::max();
        for (std::size_t n = 0; n + 1 < hops.size(); ++n) {
            const std::int64_t swept_stop = hops[n].start + swept_length(hops[n]);
            const std::int64_t gap = hops[n + 1].start - swept_stop;
            if (gap < narrowest_gap) {
                narrowest_gap = gap;
                narrowest = n;
            }
        }
        if (narrowest_gap > 0 && hops.size() <= limit) {
            break;
        }
        hops[narrowest].stop = hops[narrowest + 1].stop;
        hops.erase(hops.begin() + static_cast<std::ptrdiff_t>(narrowest) + 1);
    }

    for (MhzRange& range : hops) {
        const std::uint32_t length = swept_length(range);
        range.start = std::min(range.start, radio::MAX_FREQUENCY_MHZ - length);
        range.stop = range.start + length;
    }
    return hops;
}

SweepPlan make_common_plan(const SweepConfig& config, std::uint32_t largest_fft) {
    SweepPlan plan{};
    plan.fft_size = choose_fft_size(config.bin_width_hz, largest_fft);
    plan.bin_width_hz = double{radio::SAMPLE_RATE_HZ} / plan.fft_size;
    plan.dwell_blocks = config.dwell_blocks;
    plan.carrier_half_width = static_cast<std::uint32_t>(main_lobe_half_width(config.window));
    plan.clock_hz = radio::CLOCK_HZ;
    plan.window = config.window;
    plan.detector = config.detector;
    return plan;
}

// Assigns the bins of each tuning to the bands they fall into. Bins are counted from 0 Hz here.
class BinMapper {
  public:
    BinMapper(SweepPlan& plan, const std::vector<MhzRange>& bands)
        : plan_(plan), bins_per_mhz_(plan.fft_size / (radio::SAMPLE_RATE_HZ / MHZ)) {
        for (const MhzRange& band : bands) {
            const std::uint32_t bin_count = (band.stop - band.start) * bins_per_mhz_;
            plan_.bands.push_back(
                {static_cast<double>(band.start * MHZ), plan_.bin_count, bin_count});
            plan_.bin_count += bin_count;
            band_origins_.push_back(band.start * bins_per_mhz_);
        }
    }

    // Two tunings 5 MHz apart, each keeping the 5 MHz on either side of the middle of its
    // baseband, tile 20 MHz without gaps.
    void add_clean_step(std::uint32_t start_mhz) {
        const std::uint32_t quarter = plan_.fft_size / 4;
        for (const std::uint32_t mhz : {start_mhz, start_mhz + 5}) {
            const std::uint32_t origin = mhz * bins_per_mhz_;
            add_tuning(mhz, {{plan_.fft_size / 8 * 5, origin, quarter},
                             {plan_.fft_size / 8, origin + 2 * quarter, quarter}});
        }
    }

    // One tuning that keeps the 15 MHz around the middle of its baseband.
    void add_fast_step(std::uint32_t start_mhz) {
        const std::uint32_t half = plan_.fft_size / 8 * 3;
        const std::uint32_t origin = start_mhz * bins_per_mhz_;
        add_tuning(start_mhz, {{plan_.fft_size - half, origin, half}, {0, origin + half, half}});
    }

  private:
    void add_tuning(std::uint32_t mhz, std::initializer_list<BinSlice> runs) {
        Tuning tuning{.frequency_hz = mhz * MHZ, .slices = {}};
        for (const BinSlice& run : runs) {
            for (std::size_t n = 0; n < plan_.bands.size(); ++n) {
                const Band& band = plan_.bands[n];
                const std::uint32_t origin = band_origins_[n];
                const std::uint32_t first = std::max(run.first_bin, origin);
                const std::uint32_t last =
                    std::min(run.first_bin + run.count, origin + band.bin_count);
                if (first < last) {
                    tuning.slices.push_back({.fft_bin = run.fft_bin + first - run.first_bin,
                                             .first_bin = band.first_bin + first - origin,
                                             .count = last - first});
                }
            }
        }
        plan_.tunings.push_back(std::move(tuning));
    }

    SweepPlan& plan_;
    std::uint32_t bins_per_mhz_;
    std::vector<std::uint32_t> band_origins_;
};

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

    const std::vector<MhzRange> bands = find_bands(config.ranges);
    const std::vector<MhzRange> hops =
        choose_hops(bands, step_mhz, radio::SWEEP_RANGE_LIMIT / (config.reject_spurs ? 2 : 1));

    SweepPlan plan = make_common_plan(config, MAX_SWEEP_FFT);
    plan.hops = HopSequence{
        .ranges = {},
        .step_width_hz = step_hz,
        .lo_offset_hz = radio::BASEBAND_FILTER_HZ / 2,
        .interleaved = clean,
    };

    BinMapper mapper(plan, bands);
    const auto add_sweep = [&](bool shifted) {
        for (const MhzRange& range : hops) {
            const MhzRange tuned = shifted ? shift_tuner(range, step_mhz) : range;
            plan.hops->ranges.push_back(
                {static_cast<std::uint16_t>(tuned.start), static_cast<std::uint16_t>(tuned.stop)});
            for (std::uint32_t mhz = tuned.start; mhz < tuned.stop; mhz += step_mhz) {
                clean ? mapper.add_clean_step(mhz) : mapper.add_fast_step(mhz);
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
    tuning.slices.push_back({wrapped, 0, below_dc});
    if (count > below_dc) {
        tuning.slices.push_back({0, below_dc, count - below_dc});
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
