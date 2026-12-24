#include "device/simulated_radio.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

#include "core/acquisition/sweep_block.hpp"
#include "core/plan/radio_timing.hpp"

namespace specan {
namespace {

constexpr std::size_t BLOCKS_PER_TRANSFER = Radio::MAX_TRANSFER_BYTES / radio::BLOCK_BYTES;
constexpr double BLOCK_SECONDS = double{radio::BLOCK_SAMPLES} / radio::SAMPLE_RATE_HZ;

class SimulatedRadio final : public Radio {
  public:
    explicit SimulatedRadio(std::vector<Emitter> emitters) : scene_(std::move(emitters)) {}

    [[nodiscard]] RadioInfo info() const override {
        return {.model = "Simulated HackRF", .firmware = "none", .serial = "0"};
    }

    void set_gain(const GainSettings& gain) override {
        gain_db_ = gain.supported().total_db();
    }

    void start(const SweepPlan& plan, TransferSink& sink) override {
        stop();
        thread_ = std::jthread(
            [this, plan, &sink](const std::stop_token& stop) { run(stop, plan, sink); });
    }

    void stop() override {
        thread_ = {};
    }

    [[nodiscard]] bool is_streaming() const override {
        return thread_.joinable();
    }

    void reset() override {
        stop();
    }

  private:
    void run(const std::stop_token& stop, const SweepPlan& plan, TransferSink& sink) {
        const std::uint32_t blocks_per_capture =
            plan.is_realtime() ? 1 : 1 + radio::DISCARDED_BLOCKS;
        const std::chrono::duration<double> period(BLOCK_SECONDS * blocks_per_capture *
                                                   BLOCKS_PER_TRANSFER);

        std::vector<std::byte> transfer(MAX_TRANSFER_BYTES);
        const auto start = std::chrono::steady_clock::now();
        std::uint64_t captures = 0;

        for (std::uint64_t sent = 1; !stop.stop_requested(); ++sent) {
            for (std::size_t n = 0; n < BLOCKS_PER_TRANSFER; ++n, ++captures) {
                render_block(plan, captures, blocks_per_capture,
                             std::span(transfer)
                                 .subspan(n * radio::BLOCK_BYTES)
                                 .first<radio::BLOCK_BYTES>());
            }
            if (!sleep_until(stop, start + period * static_cast<double>(sent))) {
                return;
            }
            sink.on_transfer(transfer);
        }
    }

    void render_block(const SweepPlan& plan, std::uint64_t capture,
                      std::uint32_t blocks_per_capture, SweepBlock::MutableBytes bytes) {
        const Tuning& tuning = plan.tunings[capture / plan.dwell_blocks % plan.tunings.size()];
        const double lo_hz = static_cast<double>(tuning.frequency_hz) +
                             (plan.hops ? static_cast<double>(plan.hops->lo_offset_hz) : 0.0);
        const double time = static_cast<double>(capture * blocks_per_capture) * BLOCK_SECONDS;

        scene_.render(lo_hz, gain_db_, time,
                      std::span<IqSample, SignalScene::BLOCK_SAMPLES>(
                          reinterpret_cast<IqSample*>(bytes.data()), SignalScene::BLOCK_SAMPLES));
        if (plan.hops) {
            SweepBlock::write_header(bytes, tuning.frequency_hz);
        }
    }

    template <typename TimePoint> bool sleep_until(const std::stop_token& stop, TimePoint time) {
        std::unique_lock lock(mutex_);
        wake_.wait_until(lock, stop, time, [] { return false; });
        return !stop.stop_requested();
    }

    SignalScene scene_;
    std::atomic<int> gain_db_ = 0;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::jthread thread_;
};

} // namespace

std::unique_ptr<Radio> make_simulated_radio(std::vector<Emitter> emitters) {
    return std::make_unique<SimulatedRadio>(std::move(emitters));
}

} // namespace specan
