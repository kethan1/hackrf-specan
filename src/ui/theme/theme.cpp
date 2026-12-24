#include "ui/theme/theme.hpp"

#include <QApplication>
#include <QFontDatabase>
#include <QPalette>

#include "ui/theme/colors.hpp"
#include "ui/theme/control_style.hpp"

namespace specan::ui {

void apply_theme() {
    QPalette palette(colors::TEXT, colors::CONTROL, colors::CONTROL_HOVER, colors::WINDOW,
                     colors::HAIRLINE, colors::TEXT, colors::TEXT, colors::CONTROL, colors::WINDOW);
    palette.setColor(QPalette::AlternateBase, colors::PANEL);
    palette.setColor(QPalette::ToolTipBase, colors::CONTROL);
    palette.setColor(QPalette::ToolTipText, colors::TEXT);
    palette.setColor(QPalette::PlaceholderText, colors::MUTED_TEXT);
    palette.setColor(QPalette::Highlight, colors::SELECTION);
    palette.setColor(QPalette::HighlightedText, colors::TEXT);
    palette.setColor(QPalette::Accent, colors::ACCENT);
    for (const QPalette::ColorRole role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(QPalette::Disabled, role, colors::DISABLED_TEXT);
    }

    QApplication::setStyle(new ControlStyle);
    QApplication::setPalette(palette);
}

QFont figure_font() {
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setStyleHint(QFont::Monospace);
    font.setPointSizeF(QApplication::font().pointSizeF());
    return font;
}

QFont small_figure_font() {
    constexpr double SCALE = 0.9;
    QFont font = figure_font();
    font.setPointSizeF(font.pointSizeF() * SCALE);
    return font;
}

QFont heading_font() {
    QFont font = QApplication::font();
    font.setWeight(QFont::Medium);
    return font;
}

} // namespace specan::ui
