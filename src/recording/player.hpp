#pragma once

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

#include "core/acquisition/spectrum_consumer.hpp"
#include "recording/reader.hpp"

namespace specan::recording {

// Plays a recording to a consumer from a thread of its own. Starts right away.
class Player {
  public:
    struct State {
        std::chrono::microseconds position{0};
        bool is_playing = true;
        // Why the recording cannot be played any further.
        std::string error;
    };

    // Throws RecordingError if the file is not a recording.
    Player(const std::filesystem::path& path, SpectrumConsumer& consumer);

    // At the end, playing starts over.
    void set_playing(bool playing);
    void set_speed(double speed);
    void seek(std::chrono::microseconds position);
    // Calls the consumer's flush() from its usual thread.
    void refresh();

    [[nodiscard]] State state() const;
    [[nodiscard]] std::chrono::microseconds length() const noexcept {
        return reader_.length();
    }
    [[nodiscard]] std::chrono::system_clock::time_point started_at() const noexcept {
        return reader_.started_at();
    }

  private:
    using Clock = std::chrono::steady_clock;

    void run(const std::stop_token& stop);
    [[nodiscard]] Clock::time_point due_time() const;
    void restart_clock();
    void play_next_chunk();
    // Rebuilds what the consumer would show at a position by playing what led up to it.
    void jump_to(std::chrono::microseconds position);
    void read_chunk(std::size_t chunk);

    Reader reader_;
    SpectrumConsumer& consumer_;

    // Owned by the player's thread.
    std::size_t next_chunk_ = 0;
    std::shared_ptr<const SpectrumLayout> layout_;

    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    State state_;
    double speed_ = 1.0;
    std::optional<std::chrono::microseconds> seek_target_;
    bool needs_refresh_ = false;
    bool has_command_ = false;
    Clock::time_point clock_start_;
    std::chrono::microseconds clock_position_{0};

    std::jthread thread_;
};

} // namespace specan::recording
