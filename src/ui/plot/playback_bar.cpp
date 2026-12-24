#include "ui/plot/playback_bar.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QShortcut>
#include <QSignalBlocker>
#include <array>
#include <chrono>

#include "recording/player.hpp"
#include "ui/theme/colors.hpp"
#include "ui/theme/icons.hpp"
#include "ui/theme/theme.hpp"

namespace specan::ui {
namespace {

using namespace std::chrono_literals;

constexpr std::array SPEEDS{0.25, 0.5, 1.0, 2.0, 5.0, 20.0};
constexpr int NORMAL_SPEED = 2;

QString clock_text(std::chrono::milliseconds time) {
    const auto tenths = time.count() / 100;
    return QString("%1:%2.%3")
        .arg(tenths / 600)
        .arg(tenths / 10 % 60, 2, 10, QChar('0'))
        .arg(tenths % 10);
}

} // namespace

PlaybackBar::PlaybackBar(QWidget* parent)
    : QWidget(parent), play_(new QPushButton), position_(new QSlider(Qt::Horizontal)),
      time_(new QLabel) {
    play_->setToolTip(tr("Play or pause (Space)"));
    connect(play_, &QPushButton::clicked, this, &PlaybackBar::toggle_playing);
    connect(new QShortcut(Qt::Key_Space, this), &QShortcut::activated, this,
            &PlaybackBar::toggle_playing);

    position_->setAccessibleName(tr("Position"));
    connect(position_, &QSlider::valueChanged, this, [this](int milliseconds) {
        if (player_ != nullptr) {
            player_->seek(std::chrono::milliseconds(milliseconds));
        }
    });

    auto* speed = new QComboBox;
    speed->setToolTip(tr("Speed"));
    for (const double factor : SPEEDS) {
        speed->addItem(QString::number(factor) + QStringLiteral("×"));
    }
    speed->setCurrentIndex(NORMAL_SPEED);
    connect(speed, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (player_ != nullptr) {
            player_->set_speed(SPEEDS[static_cast<std::size_t>(index)]);
        }
    });

    auto* close = new QPushButton(tr("Close recording"));
    connect(close, &QPushButton::clicked, this, &PlaybackBar::close_requested);

    time_->setFont(figure_font());
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(16, 8, 16, 8);
    layout->setSpacing(8);
    layout->addWidget(play_);
    layout->addWidget(position_, 1);
    layout->addWidget(time_);
    layout->addWidget(speed);
    layout->addWidget(close);

    connect(this, &PlaybackBar::close_requested, speed,
            [speed] { speed->setCurrentIndex(NORMAL_SPEED); });
    connect(&timer_, &QTimer::timeout, this, &PlaybackBar::show_state);
    hide();
}

void PlaybackBar::attach(recording::Player* player) {
    const auto length = std::chrono::duration_cast<std::chrono::milliseconds>(player->length());
    {
        const QSignalBlocker blocker(position_);
        position_->setRange(0, static_cast<int>(length.count()));
        position_->setPageStep(std::max(1, position_->maximum() / 20));
    }
    player_ = player;
    show_state();
    timer_.start(100ms);
    show();
}

void PlaybackBar::detach() {
    timer_.stop();
    player_ = nullptr;
    hide();
}

void PlaybackBar::toggle_playing() {
    if (player_ != nullptr) {
        player_->set_playing(!player_->state().is_playing);
        show_state();
    }
}

void PlaybackBar::show_state() {
    const recording::Player::State state = player_->state();
    const auto position = std::chrono::duration_cast<std::chrono::milliseconds>(state.position);
    const auto length = std::chrono::duration_cast<std::chrono::milliseconds>(player_->length());

    if (!position_->isSliderDown()) {
        const QSignalBlocker blocker(position_);
        position_->setValue(static_cast<int>(position.count()));
    }
    play_->setText(state.is_playing ? tr("Pause") : tr("Play"));
    play_->setIcon(make_icon(state.is_playing ? Icon::hold : Icon::run, colors::TEXT));
    time_->setText(state.error.empty() ? clock_text(position) + " / " + clock_text(length)
                                       : QString::fromStdString(state.error));
}

} // namespace specan::ui
