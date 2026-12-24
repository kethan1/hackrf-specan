#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>

#include "cli/options.hpp"
#include "cli/sweep_printer.hpp"
#include "device/hackrf_radio.hpp"
#include "device/simulated_radio.hpp"
#include "engine/engine.hpp"
#include "specan/core/text/frequency_text.hpp"
#include "specan/recording/reader.hpp"
#include "specan/recording/recording_tap.hpp"

namespace specan::cli {
namespace {

using namespace std::chrono_literals;
using Seconds = std::chrono::duration<double>;

std::atomic<bool> interrupted = false;
static_assert(std::atomic<bool>::is_always_lock_free);

void print_plan(const SweepPlan& plan) {
    std::fprintf(stderr, "%s, %u bins of %s, %.4g ms per sweep\n",
                 plan.is_realtime() ? "real time" : "sweeping", plan.bin_count,
                 format_frequency(plan.bin_width_hz).c_str(), plan.sweep_seconds() * 1e3);
}

void print_stats(const ProcessingStats& stats, Seconds elapsed) {
    std::fprintf(stderr,
                 "%.1f s, %.2f sweeps/s, %.1f MB/s, %.1f%% of a core\n"
                 "dropped transfers %llu, missed tunings %llu, invalid blocks %llu\n",
                 elapsed.count(), static_cast<double>(stats.sweeps) / elapsed.count(),
                 static_cast<double>(stats.transfers * Radio::MAX_TRANSFER_BYTES) / 1e6 /
                     elapsed.count(),
                 100.0 * Seconds(stats.busy).count() / elapsed.count(),
                 static_cast<unsigned long long>(stats.dropped_transfers),
                 static_cast<unsigned long long>(stats.missed_tunings),
                 static_cast<unsigned long long>(stats.invalid_blocks));
}

void print_recording(const recording::Reader& recording) {
    const SpectrumLayout& layout = *recording.layout_of(0);
    std::fprintf(stderr, "%.1f s recorded, %u bins of %s\n", Seconds(recording.length()).count(),
                 layout.bin_count, format_frequency(layout.bin_width_hz).c_str());
}

int list_bands(Region region) {
    for (std::size_t n = 0; n < BAND_CATEGORIES; ++n) {
        BandSelection selection{};
        selection[n] = true;
        const std::string_view category = category_name(static_cast<BandCategory>(n));
        std::printf("%.*s\n", static_cast<int>(category.size()), category.data());
        for (const ServiceBand& band : find_bands(region, selection)) {
            std::printf("  %-18.*s %10.7g %10.7g MHz\n", static_cast<int>(band.name.size()),
                        band.name.data(), band.start_mhz, band.stop_mhz);
        }
    }
    return 0;
}

int play(const Options& options) {
    recording::Reader recording(options.play_file);
    print_recording(recording);

    SweepPrinter printer(options);
    std::shared_ptr<const SpectrumLayout> layout;
    for (std::size_t chunk = 0; chunk < recording.chunk_count(); ++chunk) {
        if (interrupted || printer.is_done()) {
            break;
        }
        if (layout != recording.layout_of(chunk)) {
            layout = recording.layout_of(chunk);
            printer.begin(layout);
        }
        printer.set_time(recording.started_at() + recording.time_of(chunk));
        recording.read(chunk, printer, {});
    }
    return 0;
}

int sweep(const Options& options) {
    SweepPrinter printer(options);
    recording::RecordingTap tap(printer);
    Engine engine(options.simulate ? RadioFactory([] { return make_simulated_radio(); })
                                   : RadioFactory(open_hackrf),
                  tap);
    engine.configure(options.sweep);
    engine.set_gain(options.gain);
    print_plan(*engine.plan());
    if (!options.record_file.empty()) {
        tap.start(options.record_file);
    }
    engine.start();

    EngineStatus status;
    std::chrono::steady_clock::time_point start;
    ProcessingStats stats_at_start;
    while (!interrupted && !printer.is_done()) {
        std::this_thread::sleep_for(10ms);

        const EngineState previous_state = std::exchange(status, engine.status()).state;
        if (status.state == EngineState::searching) {
            throw std::runtime_error(status.message);
        }
        if (tap.status().value_or(recording::Recorder::Status{}).has_failed) {
            throw std::runtime_error("The recording could not be written. Is the disk full?");
        }
        if (status.state == EngineState::running && previous_state != EngineState::running) {
            start = std::chrono::steady_clock::now();
            stats_at_start = engine.stats();
            std::fprintf(stderr, "%s, firmware %s\n", status.radio->model.c_str(),
                         status.radio->firmware.c_str());
        }
        if (status.state == EngineState::running && options.time_limit_seconds &&
            std::chrono::steady_clock::now() - start > Seconds(*options.time_limit_seconds)) {
            break;
        }
    }

    if (status.state == EngineState::running) {
        print_stats(engine.stats() - stats_at_start, std::chrono::steady_clock::now() - start);
    }
    if (const auto recorded = tap.status()) {
        std::fprintf(stderr, "recorded %.1f s, %.1f MB, %llu chunks skipped\n",
                     Seconds(recorded->length).count(), static_cast<double>(recorded->bytes) / 1e6,
                     static_cast<unsigned long long>(recorded->skipped_chunks));
    }
    return 0;
}

} // namespace
} // namespace specan::cli

int main(int argc, char* argv[]) {
    using namespace specan;

    std::signal(SIGINT, [](int) { cli::interrupted = true; });
    std::signal(SIGTERM, [](int) { cli::interrupted = true; });

    try {
        const cli::Options options =
            cli::parse_options(std::span(argv, static_cast<std::size_t>(argc)).subspan(1));
        if (options.show_help) {
            std::fputs(cli::usage(), stdout);
            return 0;
        }
        if (options.list_bands) {
            return cli::list_bands(options.region);
        }
        return options.play_file.empty() ? cli::sweep(options) : cli::play(options);
    } catch (const cli::UsageError& error) {
        std::fprintf(stderr, "specan-cli: %s\nSee specan-cli --help.\n", error.what());
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "specan-cli: %s\n", error.what());
        return 1;
    }
}
