#include "ui/session.hpp"

#include <QMetaObject>
#include <functional>
#include <utility>

namespace specan::ui {

struct Session::Playback {
    Playback(const std::filesystem::path& path, const DisplaySettings& settings,
             std::function<void()> on_frame)
        : pipeline(std::move(on_frame)), player(path, prepare(pipeline, settings)) {}

    static DisplayPipeline& prepare(DisplayPipeline& pipeline, const DisplaySettings& settings) {
        pipeline.apply(settings);
        return pipeline;
    }

    DisplayPipeline pipeline;
    recording::Player player;
};

Session::Session(RadioFactory open_radio, QObject* parent)
    : QObject(parent), live_([this] { announce_frame(); }), tap_(live_),
      engine_(std::move(open_radio), tap_, [this] {
          QMetaObject::invokeMethod(this, &Session::status_changed, Qt::QueuedConnection);
      }) {}

Session::~Session() = default;

void Session::configure(const SweepConfig& config) {
    engine_.configure(config);
}

void Session::set_gain(const GainSettings& gain) {
    engine_.set_gain(gain);
}

void Session::set_running(bool running) {
    running ? engine_.start() : engine_.stop();
}

void Session::apply(const DisplaySettings& settings) {
    const bool same_filter = settings.reject_spurs == settings_.reject_spurs;
    settings_ = settings;
    live_.apply(settings);
    engine_.refresh();
    if (playback_) {
        playback_->pipeline.apply(settings);
        playback_->player.refresh();
        if (!same_filter) {
            // The filter only sees what is played from now on.
            playback_->player.seek(playback_->player.state().position);
        }
    }
}

void Session::restart_traces() {
    if (playback_) {
        playback_->pipeline.restart_traces();
        playback_->player.refresh();
    } else {
        live_.restart_traces();
        engine_.refresh();
    }
}

void Session::start_recording(const std::filesystem::path& path) {
    tap_.start(path);
}

void Session::stop_recording() {
    tap_.stop();
}

std::optional<recording::Recorder::Status> Session::recording_status() const {
    return tap_.status();
}

void Session::open_recording(const std::filesystem::path& path) {
    auto playback = std::make_unique<Playback>(path, settings_, [this] { announce_frame(); });
    emit frame_arrived(nullptr);
    playback_ = std::move(playback);
}

void Session::close_recording() {
    emit frame_arrived(nullptr);
    playback_.reset();
    // Brings back what the radio showed last.
    apply(settings_);
}

recording::Player* Session::player() noexcept {
    return playback_ ? &playback_->player : nullptr;
}

// Runs on the thread that draws the frames. A GUI that falls behind gets one event, not one for
// each frame.
void Session::announce_frame() {
    if (!frame_is_announced_.exchange(true)) {
        QMetaObject::invokeMethod(this, &Session::deliver_frame, Qt::QueuedConnection);
    }
}

void Session::deliver_frame() {
    frame_is_announced_ = false;
    DisplayPipeline& source = playback_ ? playback_->pipeline : live_;
    if (const DisplayFrame* frame = source.take_frame()) {
        emit frame_arrived(frame);
    }
}

} // namespace specan::ui
