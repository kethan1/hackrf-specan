#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <exception>
#include <optional>
#include <stdexcept>
#include <thread>
#include <utility>

#include "cli/csv_writer.hpp"
#include "cli/options.hpp"
#include "core/filter/spur_filter.hpp"
#include "core/text/frequency_text.hpp"
#include "device/hackrf_radio.hpp"
#include "device/simulated_radio.hpp"
#include "engine/engine.hpp"

namespace specan::cli {
namespace {

using namespace std::chrono_literals;
using Seconds = std::chrono::duration<double>;

std::atomic<bool> interrupted = false;
static_assert(std::atomic<bool>::is_always_lock_free);

class SweepPrinter final : public SpectrumConsumer {
  public:
    explicit SweepPrinter(const Options& options) : options_(options), writer_(stdout) {}

    void begin(std::shared_ptr<const SpectrumLayout> layout) override {
        layout_ = std::move(layout);
        if (options_.sweep.reject_spurs) {
            spur_filter_.emplace(*layout_);
        }
    }

    void update(std::uint32_t first_bin, std::span<const float> power) override {
        if (spur_filter_) {
            power = spur_filter_->apply(first_bin, power);
        }
        if (options_.print_spectrum && !is_done()) {
            writer_.write(*layout_, first_bin, power);
        }
    }

    void end_sweep(TimePoint /*time*/) override {
        if (spur_filter_) {
            spur_filter_->end_sweep();
        }
        ++sweeps_;
    }

    [[nodiscard]] bool is_done() const {
        return options_.sweep_limit && sweeps_ >= *options_.sweep_limit;
    }

  private:
    const Options& options_;
    CsvWriter writer_;
    std::shared_ptr<const SpectrumLayout> layout_;
    std::optional<SpurFilter> spur_filter_;
    std::atomic<std::uint64_t> sweeps_ = 0;
};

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

int run(const Options& options) {
    SweepPrinter printer(options);
    Engine engine(options.simulate ? RadioFactory([] { return make_simulated_radio(); })
                                   : RadioFactory(open_hackrf),
                  printer);
    engine.configure(options.sweep);
    engine.set_gain(options.gain);
    print_plan(*engine.plan());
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
        return cli::run(options);
    } catch (const cli::UsageError& error) {
        std::fprintf(stderr, "specan-cli: %s\nSee specan-cli --help.\n", error.what());
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "specan-cli: %s\n", error.what());
        return 1;
    }
}
