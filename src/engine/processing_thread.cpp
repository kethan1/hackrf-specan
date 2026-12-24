#include "engine/processing_thread.hpp"

#include <algorithm>
#include <utility>

namespace specan {
namespace {

// 1.2 s of sweeping or 0.4 s of streaming, enough to ride out a busy system.
constexpr std::size_t RING_TRANSFERS = 64;

} // namespace

ProcessingStats operator-(const ProcessingStats& a, const ProcessingStats& b) noexcept {
    return {
        .transfers = a.transfers - b.transfers,
        .dropped_transfers = a.dropped_transfers - b.dropped_transfers,
        .sweeps = a.sweeps - b.sweeps,
        .missed_tunings = a.missed_tunings - b.missed_tunings,
        .invalid_blocks = a.invalid_blocks - b.invalid_blocks,
        .busy = a.busy - b.busy,
    };
}

ProcessingThread::ProcessingThread(SpectrumConsumer& consumer)
    : consumer_(consumer), ring_(RING_TRANSFERS), thread_([this] { run(); }) {}

ProcessingThread::~ProcessingThread() {
    stopping_ = true;
    refresh();
    thread_.join();
}

void ProcessingThread::set_plan(std::shared_ptr<const SweepPlan> plan) {
    {
        const std::lock_guard lock(plan_mutex_);
        const std::uint32_t epoch = epoch_.load(std::memory_order_relaxed) + 1;
        pending_plan_ = PendingPlan{epoch, std::move(plan)};
        epoch_.store(epoch, std::memory_order_relaxed);
    }
    refresh();
}

void ProcessingThread::on_transfer(std::span<const std::byte> transfer) noexcept {
    const bool stored = ring_.try_push([&](Transfer& slot) {
        slot.epoch = epoch_.load(std::memory_order_relaxed);
        slot.arrival = std::chrono::steady_clock::now();
        slot.size = std::min(transfer.size(), slot.bytes.size());
        std::copy_n(transfer.begin(), slot.size, slot.bytes.begin());
    });

    transfers_.fetch_add(1, std::memory_order_relaxed);
    if (stored) {
        refresh();
    } else {
        dropped_transfers_.fetch_add(1, std::memory_order_relaxed);
    }
}

void ProcessingThread::refresh() noexcept {
    wake_count_.fetch_add(1, std::memory_order_release);
    wake_count_.notify_one();
}

ProcessingStats ProcessingThread::stats() const noexcept {
    return {
        .transfers = transfers_.load(std::memory_order_relaxed),
        .dropped_transfers = dropped_transfers_.load(std::memory_order_relaxed),
        .sweeps = sweeps_.load(std::memory_order_relaxed),
        .missed_tunings = missed_tunings_.load(std::memory_order_relaxed),
        .invalid_blocks = invalid_blocks_.load(std::memory_order_relaxed),
        .busy = std::chrono::nanoseconds(busy_ns_.load(std::memory_order_relaxed)),
    };
}

int ProcessingThread::take_peak_magnitude() noexcept {
    return peak_magnitude_.exchange(0, std::memory_order_relaxed);
}

void ProcessingThread::run() {
    while (!stopping_) {
        const std::uint32_t wake_count = wake_count_.load(std::memory_order_acquire);

        adopt_pending_plan();
        while (const Transfer* transfer = ring_.front()) {
            process(*transfer);
            ring_.pop();
        }
        consumer_.flush(std::chrono::steady_clock::now());

        wake_count_.wait(wake_count, std::memory_order_acquire);
    }
}

void ProcessingThread::adopt_pending_plan() {
    std::optional<PendingPlan> pending;
    {
        const std::lock_guard lock(plan_mutex_);
        pending = std::exchange(pending_plan_, std::nullopt);
    }
    if (!pending) {
        return;
    }
    current_epoch_ = pending->epoch;
    consumer_.begin(pending->plan);
    assembler_.emplace(std::move(pending->plan), consumer_);
}

void ProcessingThread::process(const Transfer& transfer) {
    if (transfer.epoch != current_epoch_) {
        adopt_pending_plan();
    }
    // What is left in the ring from an earlier plan says nothing about the current one.
    if (transfer.epoch != current_epoch_ || !assembler_) {
        return;
    }

    const auto start = std::chrono::steady_clock::now();
    assembler_->consume(std::span(transfer.bytes).first(transfer.size), transfer.arrival);
    consumer_.flush(transfer.arrival);
    record(assembler_->take_stats(), std::chrono::steady_clock::now() - start);
}

void ProcessingThread::record(const AcquisitionStats& stats,
                              std::chrono::nanoseconds busy) noexcept {
    sweeps_.fetch_add(stats.sweeps, std::memory_order_relaxed);
    missed_tunings_.fetch_add(stats.missed_tunings, std::memory_order_relaxed);
    invalid_blocks_.fetch_add(stats.invalid_blocks, std::memory_order_relaxed);
    busy_ns_.fetch_add(busy.count(), std::memory_order_relaxed);

    int peak = peak_magnitude_.load(std::memory_order_relaxed);
    while (peak < stats.peak_magnitude &&
           !peak_magnitude_.compare_exchange_weak(peak, stats.peak_magnitude,
                                                  std::memory_order_relaxed)) {
    }
}

} // namespace specan
