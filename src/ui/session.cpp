#include "ui/session.hpp"

#include <QMetaObject>
#include <utility>

namespace specan::ui {

Session::Session(RadioFactory open_radio, QObject* parent)
    : QObject(parent), pipeline_([this] { announce_frame(); }),
      engine_(std::move(open_radio), pipeline_, [this] {
          QMetaObject::invokeMethod(this, &Session::status_changed, Qt::QueuedConnection);
      }) {}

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
    pipeline_.apply(settings);
    engine_.refresh();
}

void Session::restart_traces() {
    pipeline_.restart_traces();
    engine_.refresh();
}

// Runs on the processing thread. A GUI that falls behind gets one event, not one for each frame.
void Session::announce_frame() {
    if (!frame_is_announced_.exchange(true)) {
        QMetaObject::invokeMethod(this, &Session::deliver_frame, Qt::QueuedConnection);
    }
}

void Session::deliver_frame() {
    frame_is_announced_ = false;
    if (const DisplayFrame* frame = pipeline_.take_frame()) {
        emit frame_arrived(frame);
    }
}

} // namespace specan::ui
