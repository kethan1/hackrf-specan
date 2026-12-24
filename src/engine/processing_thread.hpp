#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <thread>

#include "core/acquisition/spectrum_assembler.hpp"
#include "device/radio.hpp"
#include "engine/spsc_ring.hpp"
#include "specan/core/spectrum/spectrum_consumer.hpp"

namespace specan {

// Totals since the start of the program.
struct ProcessingStats {
    std::uint64_t transfers = 0;
    std::uint64_t dropped_transfers = 0;
    std::uint64_t sweeps = 0;
    std::uint64_t missed_tunings = 0;
    std::uint64_t invalid_blocks = 0;
    std::chrono::nanoseconds busy{0};

    friend ProcessingStats operator-(const ProcessingStats& a, const ProcessingStats& b) noexcept;
};

// Takes transfers off the radio's thread and turns them into spectrum updates.
class ProcessingThread final : public TransferSink {
  public:
    explicit ProcessingThread(SpectrumConsumer& consumer);
    ~ProcessingThread() override;

    ProcessingThread(const ProcessingThread&) = delete;
    ProcessingThread& operator=(const ProcessingThread&) = delete;

    // Applies to every transfer that arrives from now on. The radio must not be streaming.
    void set_plan(std::shared_ptr<const SweepPlan> plan);

    void on_transfer(std::span<const std::byte> transfer) noexcept override;

    // Makes the consumer publish again although no data has arrived.
    void refresh() noexcept;

    [[nodiscard]] ProcessingStats stats() const noexcept;
    // The largest |I| or |Q| since the last call, out of 128.
    [[nodiscard]] int take_peak_magnitude() noexcept;

  private:
    struct Transfer {
        std::uint32_t epoch;
        SpectrumConsumer::TimePoint arrival;
        std::size_t size;
        std::array<std::byte, Radio::MAX_TRANSFER_BYTES> bytes;
    };

    struct PendingPlan {
        std::uint32_t epoch;
        std::shared_ptr<const SweepPlan> plan;
    };

    void run();
    void adopt_pending_plan();
    void process(const Transfer& transfer);
    void record(const AcquisitionStats& stats, std::chrono::nanoseconds busy) noexcept;

    SpectrumConsumer& consumer_;
    SpscRing<Transfer> ring_;

    std::mutex plan_mutex_;
    std::optional<PendingPlan> pending_plan_;
    std::atomic<std::uint32_t> epoch_ = 0;

    // Owned by the processing thread.
    std::uint32_t current_epoch_ = 0;
    std::optional<SpectrumAssembler> assembler_;

    std::atomic<std::uint64_t> transfers_ = 0;
    std::atomic<std::uint64_t> dropped_transfers_ = 0;
    std::atomic<std::uint64_t> sweeps_ = 0;
    std::atomic<std::uint64_t> missed_tunings_ = 0;
    std::atomic<std::uint64_t> invalid_blocks_ = 0;
    std::atomic<std::int64_t> busy_ns_ = 0;
    std::atomic<int> peak_magnitude_ = 0;

    std::atomic<std::uint32_t> wake_count_ = 0;
    std::atomic<bool> stopping_ = false;
    std::thread thread_;
};

} // namespace specan
