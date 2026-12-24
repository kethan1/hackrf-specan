#include "recording/player.hpp"

#include <algorithm>
#include <utility>

namespace specan::recording {
namespace {

using namespace std::chrono_literals;

// How much is played before a position to fill the waterfall, as far as it can be read quickly.
constexpr std::chrono::microseconds LEAD_IN = 20s;
constexpr std::size_t MAX_LEAD_IN_BYTES = 32 << 20;

// Recorded times are counted from here, since consumers expect points in time.
constexpr std::chrono::steady_clock::time_point EPOCH{1h};

} // namespace

Player::Player(const std::filesystem::path& path, SpectrumConsumer& consumer)
    : reader_(path), consumer_(consumer),
      thread_([this](const std::stop_token& stop) { run(stop); }) {}

void Player::set_playing(bool playing) {
    {
        const std::lock_guard lock(mutex_);
        if (playing && state_.position >= reader_.length()) {
            seek_target_ = 0us;
        }
        state_.is_playing = playing;
        restart_clock();
        has_command_ = true;
    }
    wake_.notify_one();
}

void Player::set_speed(double speed) {
    {
        const std::lock_guard lock(mutex_);
        speed_ = speed;
        restart_clock();
        has_command_ = true;
    }
    wake_.notify_one();
}

void Player::seek(std::chrono::microseconds position) {
    {
        const std::lock_guard lock(mutex_);
        seek_target_ = std::clamp(position, 0us, reader_.length());
        has_command_ = true;
    }
    wake_.notify_one();
}

void Player::refresh() {
    {
        const std::lock_guard lock(mutex_);
        needs_refresh_ = true;
        has_command_ = true;
    }
    wake_.notify_one();
}

Player::State Player::state() const {
    const std::lock_guard lock(mutex_);
    return state_;
}

void Player::run(const std::stop_token& stop) {
    std::unique_lock lock(mutex_);
    restart_clock();

    while (!stop.stop_requested()) {
        has_command_ = false;
        const auto seek_target = std::exchange(seek_target_, std::nullopt);
        const bool needs_refresh = std::exchange(needs_refresh_, false);
        const bool is_due = state_.is_playing && Clock::now() >= due_time();

        if (!seek_target && !needs_refresh && !is_due) {
            const auto was_interrupted = [this] { return has_command_; };
            if (state_.is_playing) {
                wake_.wait_until(lock, stop, due_time(), was_interrupted);
            } else {
                wake_.wait(lock, stop, was_interrupted);
            }
            continue;
        }

        lock.unlock();
        std::string error;
        try {
            if (seek_target) {
                jump_to(*seek_target);
            } else if (is_due) {
                play_next_chunk();
            }
            consumer_.flush(EPOCH + reader_.time_of(std::max<std::size_t>(next_chunk_, 1) - 1));
        } catch (const RecordingError& failure) {
            error = failure.what();
        }
        lock.lock();

        if (seek_target) {
            state_.position = *seek_target;
            restart_clock();
        } else if (is_due) {
            state_.position = reader_.time_of(next_chunk_ - 1);
        }
        if (!error.empty()) {
            state_.error = std::move(error);
            state_.is_playing = false;
        } else if (next_chunk_ == reader_.chunk_count() && !seek_target_) {
            state_.is_playing = false;
        }
    }
}

Player::Clock::time_point Player::due_time() const {
    const std::chrono::duration<double, std::micro> ahead =
        reader_.time_of(std::min(next_chunk_, reader_.chunk_count() - 1)) - clock_position_;
    return clock_start_ + std::chrono::duration_cast<Clock::duration>(ahead / speed_);
}

void Player::restart_clock() {
    clock_start_ = Clock::now();
    clock_position_ = state_.position;
}

void Player::play_next_chunk() {
    read_chunk(next_chunk_);
    ++next_chunk_;
}

void Player::jump_to(std::chrono::microseconds position) {
    const std::size_t target = reader_.chunk_at(position);

    std::size_t first = target;
    std::size_t bytes = 0;
    while (first > 0 && reader_.layout_of(first - 1) == reader_.layout_of(target) &&
           position - reader_.time_of(first - 1) <= LEAD_IN && bytes <= MAX_LEAD_IN_BYTES) {
        --first;
        bytes += reader_.size_of(first);
    }

    // A copy, because a consumer keeps what it has for a layout that it already knows.
    layout_ = reader_.layout_of(target);
    consumer_.begin(std::make_shared<const SpectrumLayout>(*layout_));
    for (next_chunk_ = first; next_chunk_ <= target; ++next_chunk_) {
        read_chunk(next_chunk_);
    }
}

void Player::read_chunk(std::size_t chunk) {
    if (layout_ != reader_.layout_of(chunk)) {
        layout_ = reader_.layout_of(chunk);
        consumer_.begin(layout_);
    }
    reader_.read(chunk, consumer_, EPOCH + reader_.time_of(chunk));
}

} // namespace specan::recording
