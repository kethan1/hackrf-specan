#include "ui/theme.hpp"

#include <QApplication>
#include <QPalette>

namespace specan::ui {

void apply_theme() {
    constexpr QColor WINDOW{28, 32, 38};
    constexpr QColor FIELD{19, 22, 27};
    constexpr QColor BUTTON{44, 50, 58};
    constexpr QColor TEXT{218, 223, 228};
    constexpr QColor FAINT_TEXT{112, 120, 129};
    constexpr QColor ACCENT{58, 143, 122};

    QPalette palette(TEXT, BUTTON, BUTTON.lighter(130), WINDOW.darker(140), WINDOW.darker(110),
                     TEXT, Qt::white, FIELD, WINDOW);
    palette.setColor(QPalette::AlternateBase, WINDOW);
    palette.setColor(QPalette::ToolTipBase, BUTTON);
    palette.setColor(QPalette::ToolTipText, TEXT);
    palette.setColor(QPalette::PlaceholderText, FAINT_TEXT);
    palette.setColor(QPalette::Highlight, ACCENT);
    palette.setColor(QPalette::Accent, ACCENT);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    for (const QPalette::ColorRole role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(QPalette::Disabled, role, FAINT_TEXT);
    }

    QApplication::setStyle("Fusion");
    QApplication::setPalette(palette);
}

} // namespace specan::ui
