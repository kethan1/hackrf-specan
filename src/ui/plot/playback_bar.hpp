#pragma once

#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QWidget>

namespace specan::recording {
class Player;
}

namespace specan::ui {

// Controls for the recording that is being played.
class PlaybackBar final : public QWidget {
    Q_OBJECT

  public:
    explicit PlaybackBar(QWidget* parent = nullptr);

    // The player has to exist until it is detached.
    void attach(recording::Player* player);
    void detach();

  signals:
    void close_requested();

  private:
    void toggle_playing();
    void show_state();

    recording::Player* player_ = nullptr;
    QPushButton* play_;
    QSlider* position_;
    QLabel* time_;
    QTimer timer_;
};

} // namespace specan::ui
