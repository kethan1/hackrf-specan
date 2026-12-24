#pragma once

#include <QFormLayout>
#include <QHBoxLayout>
#include <QWidget>

namespace specan::ui {

// A titled part of the side bar. All sections share one row height and one column for labels.
class Section : public QWidget {
    Q_OBJECT

  public:
    explicit Section(const QString& title, QWidget* parent = nullptr);

  protected:
    // Goes to the right of the title.
    void set_header_widget(QWidget* widget);

    void add_row(const QString& label, QWidget* widget);
    void add_row(QWidget* widget);
    // Two widgets of the same width.
    void add_row(QWidget* left, QWidget* right);

    void paintEvent(QPaintEvent* event) override;

  private:
    QHBoxLayout* header_;
    QFormLayout* rows_;
};

// Lines widgets up with the usual gap. The first one takes the space that is left.
[[nodiscard]] QWidget* join(std::initializer_list<QWidget*> widgets);

} // namespace specan::ui
