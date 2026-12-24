#include "ui/theme/control_style.hpp"

#include <QPainter>
#include <QStyleOption>
#include <QToolBar>
#include <algorithm>

#include "ui/theme/colors.hpp"
#include "ui/theme/icons.hpp"

namespace specan::ui {
namespace {

constexpr int CONTROL_HEIGHT = 24;
constexpr int TOOL_HEIGHT = 32;
constexpr int TEXT_PADDING = 8;
constexpr int ARROW_WIDTH = 24;
constexpr int ICON_SIZE = 16;
constexpr int ICON_GAP = 8;
constexpr int TOOL_PADDING = 12;

constexpr qreal CONTROL_RADIUS = 6;
constexpr qreal SMALL_RADIUS = 4;

constexpr int GROOVE_HEIGHT = 4;
constexpr int HANDLE_SIZE = 12;

constexpr int SCROLL_BAR_WIDTH = 12;
constexpr int SCROLL_HANDLE_MARGIN = 4;
constexpr int SHORTEST_SCROLL_HANDLE = 32;

bool is_enabled(const QStyleOption& option) {
    return option.state.testFlag(QStyle::State_Enabled);
}

bool is_hovered(const QStyleOption& option) {
    return is_enabled(option) && option.state.testFlag(QStyle::State_MouseOver);
}

bool is_primary(const QWidget* widget) {
    return widget != nullptr && widget->property(ControlStyle::PRIMARY).toBool();
}

bool shows_focus(const QStyleOption& option) {
    return option.state.testFlag(QStyle::State_HasFocus) &&
           option.state.testFlag(QStyle::State_KeyboardFocusChange);
}

void draw_box(QPainter& painter, const QRectF& area, qreal radius, const QColor& fill,
              const QColor& outline) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(outline, 1));
    painter.setBrush(fill);
    painter.drawRoundedRect(area.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter.restore();
}

void draw_control(QPainter& painter, const QStyleOption& option) {
    const bool is_pressed = option.state.testFlag(QStyle::State_Sunken);
    const QColor fill = !is_enabled(option)                 ? colors::PANEL
                        : is_hovered(option) && !is_pressed ? colors::CONTROL_HOVER
                                                            : colors::CONTROL;
    draw_box(painter, option.rect, CONTROL_RADIUS, fill,
             shows_focus(option) ? colors::ACCENT : colors::HAIRLINE);
}

QRect centered(const QRect& area, int width, int height) {
    QRect rect(0, 0, width, height);
    rect.moveCenter(area.center());
    return rect;
}

QColor arrow_color(const QStyleOption& option) {
    return is_enabled(option) ? colors::SECONDARY_TEXT : colors::DISABLED_TEXT;
}

int tool_label_width(const QStyleOptionToolButton& button) {
    const int icon = button.icon.isNull() ? 0 : ICON_SIZE;
    const int text = button.text.isEmpty() || button.toolButtonStyle == Qt::ToolButtonIconOnly
                         ? 0
                         : button.fontMetrics.horizontalAdvance(button.text);
    return icon + text + (icon > 0 && text > 0 ? ICON_GAP : 0);
}

void draw_tool_label(QPainter& painter, const QStyleOptionToolButton& button, const QColor& color) {
    QRect area = centered(button.rect, tool_label_width(button), button.rect.height());
    if (!button.icon.isNull()) {
        const QRect icon(area.left(), area.center().y() - ICON_SIZE / 2 + 1, ICON_SIZE, ICON_SIZE);
        button.icon.paint(&painter, icon, Qt::AlignCenter,
                          is_enabled(button) ? QIcon::Normal : QIcon::Disabled);
        area.setLeft(icon.right() + 1 + ICON_GAP);
    }
    if (button.toolButtonStyle != Qt::ToolButtonIconOnly) {
        painter.setPen(color);
        painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, button.text);
    }
}

void draw_slider(QPainter& painter, const QStyleOptionSlider& slider, const QRect& handle) {
    const QRect groove = centered(slider.rect, slider.rect.width(), GROOVE_HEIGHT);
    QRect filled = groove;
    filled.setRight(handle.center().x());

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors::CONTROL_HOVER);
    painter.drawRoundedRect(groove, GROOVE_HEIGHT / 2.0, GROOVE_HEIGHT / 2.0);
    painter.setBrush(is_enabled(slider) ? colors::ACCENT : colors::DISABLED_TEXT);
    painter.drawRoundedRect(filled, GROOVE_HEIGHT / 2.0, GROOVE_HEIGHT / 2.0);

    if (shows_focus(slider)) {
        painter.setPen(QPen(colors::ACCENT, 1.5));
    }
    painter.setBrush(is_enabled(slider) ? colors::TEXT : colors::MUTED_TEXT);
    painter.drawEllipse(centered(handle, HANDLE_SIZE, HANDLE_SIZE));
    painter.restore();
}

void draw_scroll_bar(QPainter& painter, const QStyleOptionSlider& bar, const QRect& handle) {
    if (bar.maximum <= bar.minimum) {
        return;
    }
    const bool is_active = is_hovered(bar) || bar.state.testFlag(QStyle::State_Sunken);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(is_active ? colors::MUTED_TEXT : colors::CONTROL_HOVER);
    const int margin = SCROLL_HANDLE_MARGIN;
    painter.drawRoundedRect(handle.adjusted(margin, margin, -margin, -margin), 2, 2);
    painter.restore();
}

} // namespace

ControlStyle::ControlStyle() : QProxyStyle("Fusion") {}

void ControlStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option,
                                 QPainter* painter, const QWidget* widget) const {
    switch (element) {
    case PE_PanelButtonCommand:
    case PE_PanelButtonTool:
        draw_control(*painter, *option);
        return;

    case PE_PanelLineEdit: {
        // Spin boxes contain a line edit without a frame and draw the field themselves.
        const auto* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
        if (frame != nullptr && frame->lineWidth > 0) {
            const bool has_focus = option->state.testFlag(State_HasFocus);
            draw_box(*painter, option->rect, CONTROL_RADIUS,
                     is_enabled(*option) ? colors::CONTROL : colors::PANEL,
                     has_focus ? colors::ACCENT : colors::HAIRLINE);
        }
        return;
    }

    case PE_IndicatorCheckBox: {
        const bool is_checked = option->state.testFlag(State_On);
        draw_box(*painter, option->rect, SMALL_RADIUS,
                 is_hovered(*option) ? colors::CONTROL_HOVER : colors::CONTROL,
                 shows_focus(*option) ? colors::ACCENT : colors::HAIRLINE);
        if (is_checked) {
            draw_icon(*painter, option->rect, Icon::check,
                      is_enabled(*option) ? colors::ACCENT : colors::DISABLED_TEXT);
        }
        return;
    }

    case PE_IndicatorToolBarSeparator: {
        const int x = option->rect.center().x();
        painter->fillRect(QRect(x, option->rect.center().y() - 8, 1, 16), colors::HAIRLINE);
        return;
    }

    case PE_PanelStatusBar:
        painter->fillRect(option->rect, colors::WINDOW);
        painter->fillRect(QRect(option->rect.topLeft(), QSize(option->rect.width(), 1)),
                          colors::HAIRLINE);
        return;

    // The outlines above show the focus.
    case PE_FrameFocusRect:
    case PE_FrameStatusBarItem:
        return;

    default:
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
}

void ControlStyle::drawControl(ControlElement element, const QStyleOption* option,
                               QPainter* painter, const QWidget* widget) const {
    switch (element) {
    case CE_ToolBar:
        painter->fillRect(option->rect, colors::WINDOW);
        painter->fillRect(
            QRect(option->rect.left(), option->rect.bottom(), option->rect.width(), 1),
            colors::HAIRLINE);
        return;

    case CE_Splitter: {
        const bool is_vertical_line = option->state.testFlag(State_Horizontal);
        const QRect line = is_vertical_line ? centered(option->rect, 1, option->rect.height())
                                            : centered(option->rect, option->rect.width(), 1);
        painter->fillRect(line, is_hovered(*option) ? colors::MUTED_TEXT : colors::HAIRLINE);
        return;
    }

    case CE_ToolButtonLabel:
        if (const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
            const QColor color = !is_enabled(*option)               ? colors::DISABLED_TEXT
                                 : is_primary(widget)               ? colors::ON_ACCENT
                                 : option->state.testFlag(State_On) ? colors::ACCENT
                                                                    : colors::TEXT;
            draw_tool_label(*painter, *button, color);
            return;
        }
        break;

    default:
        break;
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

void ControlStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                                      QPainter* painter, const QWidget* widget) const {
    switch (control) {
    case CC_ComboBox: {
        draw_control(*painter, *option);
        const QRect arrow = proxy()->subControlRect(CC_ComboBox, option, SC_ComboBoxArrow, widget);
        draw_icon(*painter, centered(arrow, ICON_SIZE, ICON_SIZE), Icon::chevron_down,
                  arrow_color(*option));
        return;
    }

    case CC_SpinBox: {
        const bool has_focus = option->state.testFlag(State_HasFocus);
        draw_box(*painter, option->rect, CONTROL_RADIUS,
                 is_enabled(*option) ? colors::CONTROL : colors::PANEL,
                 has_focus ? colors::ACCENT : colors::HAIRLINE);
        for (const auto& [part, icon] : {std::pair{SC_SpinBoxUp, Icon::chevron_up},
                                         std::pair{SC_SpinBoxDown, Icon::chevron_down}}) {
            const QRect button = proxy()->subControlRect(CC_SpinBox, option, part, widget);
            const bool is_active = is_hovered(*option) && option->activeSubControls == part;
            draw_icon(*painter, centered(button, 12, 12), icon,
                      is_active ? colors::TEXT : arrow_color(*option));
        }
        return;
    }

    case CC_Slider:
        if (const auto* slider = qstyleoption_cast<const QStyleOptionSlider*>(option)) {
            draw_slider(*painter, *slider,
                        proxy()->subControlRect(control, option, SC_SliderHandle, widget));
            return;
        }
        break;

    case CC_ScrollBar:
        if (const auto* bar = qstyleoption_cast<const QStyleOptionSlider*>(option)) {
            draw_scroll_bar(*painter, *bar,
                            proxy()->subControlRect(control, option, SC_ScrollBarSlider, widget));
            return;
        }
        break;

    case CC_ToolButton:
        if (const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
            // A button that opens a menu shows a chevron as its icon instead of a second arrow.
            QStyleOptionToolButton plain = *button;
            plain.features &= ~QStyleOptionToolButton::HasMenu;
            if (is_primary(widget) && is_enabled(*option)) {
                draw_box(*painter, option->rect, CONTROL_RADIUS,
                         is_hovered(*option) ? colors::ACCENT.lighter(108) : colors::ACCENT,
                         Qt::transparent);
                proxy()->drawControl(CE_ToolButtonLabel, &plain, painter, widget);
                return;
            }
            QProxyStyle::drawComplexControl(control, &plain, painter, widget);
            return;
        }
        break;

    default:
        break;
    }
    QProxyStyle::drawComplexControl(control, option, painter, widget);
}

QRect ControlStyle::subControlRect(ComplexControl control, const QStyleOptionComplex* option,
                                   SubControl sub_control, const QWidget* widget) const {
    const QRect area = option->rect;
    if (control == CC_ComboBox || control == CC_SpinBox) {
        const QRect arrows(area.right() - ARROW_WIDTH + 1, area.top(), ARROW_WIDTH, area.height());
        const QRect text = area.adjusted(TEXT_PADDING, 1, -ARROW_WIDTH, -1);
        if (control == CC_ComboBox) {
            if (sub_control == SC_ComboBoxArrow) {
                return arrows;
            }
            if (sub_control == SC_ComboBoxEditField) {
                return text;
            }
        } else {
            const int half = area.height() / 2;
            switch (sub_control) {
            case SC_SpinBoxUp:
                return arrows.adjusted(0, 0, 0, -half);
            case SC_SpinBoxDown:
                return arrows.adjusted(0, half, 0, 0);
            case SC_SpinBoxEditField:
                return text;
            default:
                break;
            }
        }
    }

    const auto* bar = qstyleoption_cast<const QStyleOptionSlider*>(option);
    if (control == CC_ScrollBar && bar != nullptr) {
        const bool is_horizontal = bar->orientation == Qt::Horizontal;
        const int length = is_horizontal ? area.width() : area.height();
        const int range = bar->maximum - bar->minimum;
        const int handle = range > 0 ? std::clamp(length * bar->pageStep / (range + bar->pageStep),
                                                  std::min(SHORTEST_SCROLL_HANDLE, length), length)
                                     : length;
        const int position = sliderPositionFromValue(
            bar->minimum, bar->maximum, bar->sliderPosition, length - handle, bar->upsideDown);
        const auto part = [&](int start, int size) {
            return is_horizontal ? QRect(area.left() + start, area.top(), size, area.height())
                                 : QRect(area.left(), area.top() + start, area.width(), size);
        };
        switch (sub_control) {
        case SC_ScrollBarGroove:
            return area;
        case SC_ScrollBarSlider:
            return part(position, handle);
        case SC_ScrollBarSubPage:
            return part(0, position);
        case SC_ScrollBarAddPage:
            return part(position + handle, length - position - handle);
        default:
            return {};
        }
    }
    return QProxyStyle::subControlRect(control, option, sub_control, widget);
}

QSize ControlStyle::sizeFromContents(ContentsType type, const QStyleOption* option,
                                     const QSize& size, const QWidget* widget) const {
    const int text_height = option != nullptr ? option->fontMetrics.height() : 0;
    const int height = std::max(CONTROL_HEIGHT, (text_height + 4 + 3) / 4 * 4);

    switch (type) {
    case CT_PushButton:
        return {size.width() + 2 * TEXT_PADDING, height};
    case CT_ComboBox:
        return {size.width() + 2 * TEXT_PADDING + ARROW_WIDTH, height};
    case CT_SpinBox:
        return {size.width() + TEXT_PADDING + ARROW_WIDTH, height};
    case CT_LineEdit:
        return {size.width() + TEXT_PADDING, height};
    case CT_CheckBox:
        return {QProxyStyle::sizeFromContents(type, option, size, widget).width(), height};
    case CT_ToolButton:
        if (const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option);
            button != nullptr && widget != nullptr &&
            qobject_cast<const QToolBar*>(widget->parentWidget()) != nullptr) {
            return {tool_label_width(*button) + 2 * TOOL_PADDING, TOOL_HEIGHT};
        }
        return {height, height};
    default:
        return QProxyStyle::sizeFromContents(type, option, size, widget);
    }
}

int ControlStyle::pixelMetric(PixelMetric metric, const QStyleOption* option,
                              const QWidget* widget) const {
    switch (metric) {
    case PM_IndicatorWidth:
    case PM_IndicatorHeight:
    case PM_SmallIconSize:
    case PM_ButtonIconSize:
    case PM_ToolBarIconSize:
        return ICON_SIZE;
    case PM_CheckBoxLabelSpacing:
        return 8;
    case PM_ScrollBarExtent:
        return SCROLL_BAR_WIDTH;
    case PM_SliderLength:
    case PM_SliderThickness:
    case PM_SliderControlThickness:
        return HANDLE_SIZE + 4;
    case PM_ToolBarItemSpacing:
        return 4;
    case PM_ToolBarItemMargin:
        return 4;
    case PM_ToolBarFrameWidth:
        return 0;
    case PM_ToolBarSeparatorExtent:
        return 16;
    case PM_SplitterWidth:
        return 8;
    case PM_ButtonShiftHorizontal:
    case PM_ButtonShiftVertical:
        return 0;
    default:
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

int ControlStyle::styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
                            QStyleHintReturn* result) const {
    switch (hint) {
    case SH_ComboBox_Popup:
        return 0;
    // A click anywhere on a slider goes there.
    case SH_Slider_AbsoluteSetButtons:
        return Qt::LeftButton;
    default:
        return QProxyStyle::styleHint(hint, option, widget, result);
    }
}

} // namespace specan::ui
