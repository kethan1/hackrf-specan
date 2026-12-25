#include "cli/options.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <concepts>
#include <optional>
#include <string>
#include <string_view>

#include "specan/core/text/frequency_text.hpp"
#include "specan/core/text/number_text.hpp"

namespace specan::cli {
namespace {

template <typename T> struct Choice {
    std::string_view name;
    T value;
};

constexpr std::array WINDOWS{
    Choice{"hann", WindowType::hann},
    Choice{"blackman-harris", WindowType::blackman_harris},
    Choice{"flat-top", WindowType::flat_top},
    Choice{"rectangular", WindowType::rectangular},
};
constexpr std::array DETECTORS{
    Choice{"average", Detector::average},
    Choice{"peak", Detector::peak},
};

constexpr std::array REGIONS{
    Choice{"us", Region::united_states},
    Choice{"europe", Region::europe},
};
constexpr std::array CATEGORIES{
    Choice{"cellular", BandCategory::cellular_downlink},
    Choice{"cellular-uplink", BandCategory::cellular_uplink},
    Choice{"wifi-ism", BandCategory::wifi_and_ism},
    Choice{"broadcast", BandCategory::broadcast},
    Choice{"air-marine", BandCategory::aviation_and_marine},
    Choice{"two-way", BandCategory::two_way_radio},
    Choice{"amateur", BandCategory::amateur_radio},
    Choice{"navigation", BandCategory::satellite_navigation},
};
static_assert(CATEGORIES.size() == BAND_CATEGORIES);

// Walks over the arguments and complains about values that are missing or malformed.
class ArgumentReader {
  public:
    explicit ArgumentReader(std::span<const char* const> arguments) : remaining_(arguments) {}

    bool next() {
        if (remaining_.empty()) {
            return false;
        }
        name_ = take();
        return true;
    }

    [[nodiscard]] bool is(std::string_view short_name, std::string_view long_name) const {
        return name_ == short_name || name_ == long_name;
    }

    [[nodiscard]] std::string_view value() {
        if (remaining_.empty()) {
            throw UsageError(std::string(name_) + " needs a value");
        }
        return take();
    }

    template <std::integral T> [[nodiscard]] T number() {
        const std::string_view text = value();
        T result{};
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);
        if (error != std::errc() || end != text.data() + text.size()) {
            reject(text);
        }
        return result;
    }

    [[nodiscard]] double decimal() {
        const std::string_view text = value();
        std::string_view rest = text;
        const std::optional<double> result = take_number(rest);
        if (!result || !rest.empty()) {
            reject(text);
        }
        return *result;
    }

    [[nodiscard]] double frequency(double default_unit_hz) {
        return to_frequency(value(), default_unit_hz);
    }

    [[nodiscard]] FrequencyRange range() {
        const std::string_view text = value();
        const std::size_t separator = text.find(':');
        if (separator == std::string_view::npos) {
            reject(text);
        }
        return {static_cast<std::uint64_t>(to_frequency(text.substr(0, separator), 1e6)),
                static_cast<std::uint64_t>(to_frequency(text.substr(separator + 1), 1e6))};
    }

    template <typename T, std::size_t N>
    [[nodiscard]] T choice(const std::array<Choice<T>, N>& choices) {
        const std::string_view text = value();
        const auto found = std::ranges::find(choices, text, &Choice<T>::name);
        if (found == choices.end()) {
            reject(text);
        }
        return found->value;
    }

    [[noreturn]] void reject_name() const {
        throw UsageError("unknown option " + std::string(name_));
    }

  private:
    std::string_view take() {
        const std::string_view argument = remaining_.front();
        remaining_ = remaining_.subspan(1);
        return argument;
    }

    [[nodiscard]] double to_frequency(std::string_view text, double default_unit_hz) const {
        const std::optional<double> result = parse_frequency(text, default_unit_hz);
        if (!result) {
            reject(text);
        }
        return *result;
    }

    [[noreturn]] void reject(std::string_view text) const {
        throw UsageError("\"" + std::string(text) + "\" is not a valid value for " +
                         std::string(name_));
    }

    std::span<const char* const> remaining_;
    std::string_view name_;
};

} // namespace

Options parse_options(std::span<const char* const> arguments) {
    Options options;
    std::vector<FrequencyRange> ranges;
    BandSelection bands{};

    ArgumentReader reader(arguments);
    while (reader.next()) {
        if (reader.is("-f", "--range")) {
            ranges.push_back(reader.range());
        } else if (reader.is("-b", "--bands")) {
            bands[static_cast<std::size_t>(reader.choice(CATEGORIES))] = true;
        } else if (reader.is("", "--region")) {
            options.region = reader.choice(REGIONS);
        } else if (reader.is("", "--list-bands")) {
            options.list_bands = true;
        } else if (reader.is("-w", "--bin-width")) {
            options.sweep.bin_width_hz = reader.frequency(1.0);
        } else if (reader.is("-d", "--dwell")) {
            options.sweep.dwell_blocks = reader.number<std::uint32_t>();
        } else if (reader.is("", "--window")) {
            options.sweep.window = reader.choice(WINDOWS);
        } else if (reader.is("", "--detector")) {
            options.sweep.detector = reader.choice(DETECTORS);
        } else if (reader.is("", "--fast")) {
            options.sweep.style = SweepStyle::fast;
        } else if (reader.is("", "--reject-spurs")) {
            options.sweep.reject_spurs = true;
        } else if (reader.is("", "--no-realtime")) {
            options.sweep.prefer_realtime = false;
        } else if (reader.is("-l", "--lna")) {
            options.gain.lna_db = reader.number<int>();
        } else if (reader.is("-g", "--vga")) {
            options.gain.vga_db = reader.number<int>();
        } else if (reader.is("-a", "--amp")) {
            options.gain.amp = true;
        } else if (reader.is("-p", "--antenna-power")) {
            options.gain.antenna_power = true;
        } else if (reader.is("-n", "--sweeps")) {
            options.sweep_limit = reader.number<std::uint64_t>();
        } else if (reader.is("-t", "--time")) {
            options.time_limit_seconds = reader.decimal();
        } else if (reader.is("-r", "--record")) {
            options.record_file = reader.value();
        } else if (reader.is("", "--play")) {
            options.play_file = reader.value();
        } else if (reader.is("", "--stats")) {
            options.print_spectrum = false;
        } else if (reader.is("", "--simulate")) {
            options.simulate = true;
        } else if (reader.is("-h", "--help")) {
            options.show_help = true;
        } else {
            reader.reject_name();
        }
    }

    if (!options.record_file.empty() && !options.play_file.empty()) {
        throw UsageError("--record and --play cannot be combined");
    }
    const std::vector<FrequencyRange> selected = to_ranges(find_bands(options.region, bands));
    ranges.insert(ranges.end(), selected.begin(), selected.end());
    if (!ranges.empty()) {
        options.sweep.ranges = std::move(ranges);
    }
    return options;
}

const char* usage() {
    return R"(Usage: specan-cli [options]

Sweeps with a HackRF and prints the spectrum in the format of hackrf_sweep.

  -f, --range START:STOP   Range in MHz, or with a unit: 2.4G:2.5G. Repeatable.
  -b, --bands SERVICE      Sweep the bands of a service: cellular, cellular-uplink,
                           wifi-ism, broadcast, air-marine, two-way, amateur or
                           navigation. Repeatable.
      --region NAME        us or europe, for --bands.
      --list-bands         Print all bands of the region.
  -w, --bin-width WIDTH    Bin width in Hz, or with a unit: 100k.
  -d, --dwell BLOCKS       Blocks of 8192 samples to combine per tuning.
      --window NAME        hann, blackman-harris, flat-top or rectangular.
      --detector NAME      average or peak.
      --fast               Sweep 1.5 times faster, with slightly more noise at
                           the center of each tuning.
      --reject-spurs       Remove carriers that the HackRF produces by itself.
                           Also hides very short and narrow transmissions.
      --no-realtime        Sweep even if the range fits into one tuning.

  -l, --lna DB             0 to 40 in steps of 8.
  -g, --vga DB             0 to 62 in steps of 2.
  -a, --amp                Switch on the 14 dB amplifier.
  -p, --antenna-power      Power the antenna port.

  -n, --sweeps COUNT       Stop after this many sweeps.
  -t, --time SECONDS       Stop after this time.
  -r, --record FILE        Record to a file while sweeping.
      --play FILE          Read a recording instead of the HackRF.
      --stats              Print performance figures instead of the spectrum.
      --simulate           Use a simulated HackRF.
  -h, --help
)";
}

} // namespace specan::cli
