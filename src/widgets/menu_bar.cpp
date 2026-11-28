#include "crui/widgets/menu_bar.h"

#include "crui/theme.h"

#include <algorithm>
#include <utility>

#include "crui/layout.h"
#include "crui/popup.h"
#include "crui/widgets/button.h"
#include "crui/widgets/panel.h"
#include "crui/window.h"

namespace crui {

MenuBar::MenuBar() {
    style_.font.size = 12.0f;
    setPreferredSize({400.0f, 32.0f});
}

void MenuBar::addMenu(std::string text, std::vector<MenuBarItem> items) {
    menus_.push_back({std::move(text), std::move(items)});
    invalidate();
}

void MenuBar::clearMenus() {
    menus_.clear();
    invalidate();
}

void MenuBar::setStyle(const MenuBarStyle& style) {
    style_ = style;
    invalidate();
}

float MenuBar::titleWidth(std::size_t index) const {
    if (window() == nullptr || index >= menus_.size()) {
        return 80.0f;
    }
    const float textWidth =
        window()->measureText(menus_[index].text, style_.font).width;
    return std::max(54.0f, textWidth + 26.0f);
}

Rect MenuBar::titleRect(std::size_t index) const {
    float x = 0.0f;
    for (std::size_t i = 0; i < index; ++i) {
        x += titleWidth(i);
    }
    return {x, 0.0f, titleWidth(index), height()};
}

int MenuBar::titleAt(float x) const {
    for (std::size_t i = 0; i < menus_.size(); ++i) {
        if (titleRect(i).contains({x, 1.0f})) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void MenuBar::onPaint(Painter& painter) {
    if (style_.background.visible()) {
        painter.fillRect({0.0f, 0.0f, width(), height()}, style_.background);
    }

    const bool popupOpen = popup_ != nullptr && popup_->isOpen();
    for (std::size_t i = 0; i < menus_.size(); ++i) {
        const Rect rect = titleRect(i);
        if ((popupOpen && openIndex_ == static_cast<int>(i)) ||
            hoveredIndex_ == static_cast<int>(i)) {
            painter.fillRoundRect({rect.x + 3.0f, 3.0f, rect.width - 6.0f,
                                   std::max(0.0f, height() - 6.0f)},
                                  6.0f,
                                  style_.hoverBackground);
        }

        TextStyle text;
        text.font = style_.font;
        text.color = (popupOpen && openIndex_ == static_cast<int>(i))
                         ? style_.activeText
                         : style_.text;
        text.align = TextAlign::Center;
        text.valign = TextVAlign::Middle;
        painter.drawText(menus_[i].text, rect, text);
    }
}

bool MenuBar::ensurePopup() {
    if (popup_ != nullptr) {
        return true;
    }
    Window* owner = window();
    if (owner == nullptr) {
        return false;
    }
    popup_ = owner->addChild<Popup>();
    popup_->setBackground(Color::hex(0x0D1626));
    popup_->setBorder(Color::hex(0x34465F), 1.0f);
    popup_->setCornerRadius(8.0f);
    return true;
}

void MenuBar::openMenu(int index) {
    if (index < 0 || index >= static_cast<int>(menus_.size()) || !ensurePopup()) {
        return;
    }

    openIndex_ = index;
    popup_->clearChildren();
    auto* layout = popup_->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 2.0f, Insets{4.0f});

    ButtonStyle itemStyle;
    itemStyle.background = Color::transparent();
    itemStyle.hoverBackground = Color::hex(0x17233A);
    itemStyle.pressedBackground = Color::hex(0x1D2B47);
    itemStyle.textColor = Color::hex(0xD6E2F5);
    itemStyle.cornerRadius = Theme::smallRadius(6.0f);
    itemStyle.font.size = 12.0f;

    float popupHeight = 8.0f;
    for (const MenuBarItem& item : menus_[static_cast<std::size_t>(index)].items) {
        if (item.separator) {
            auto* line = popup_->addChild<Panel>();
            line->setBackground(style_.separator);
            line->setPreferredSize({1.0f, 1.0f});
            layout->add(*line);
            popupHeight += 3.0f;
            continue;
        }
        auto* button = popup_->addChild<Button>(
            (item.checked ? "✓  " : "") + item.text);
        button->setStyle(itemStyle);
        button->setEnabled(item.enabled);
        button->setPreferredSize({172.0f, 30.0f});
        layout->add(*button);
        popupHeight += 32.0f;
        if (item.action) {
            auto action = item.action;
            button->clicked.connect([this, action = std::move(action)] {
                if (popup_ != nullptr) {
                    popup_->close();
                }
                if (action) {
                    action();
                }
            });
        }
    }

    const Rect rect = titleRect(static_cast<std::size_t>(index));
    const Point origin = mapToWindow({rect.x, height()});
    Window* owner = window();
    float y = origin.y;
    if (owner != nullptr && y + popupHeight > owner->height()) {
        y = std::max(0.0f, origin.y - popupHeight - height());
    }
    popup_->open({origin.x, y, 188.0f, popupHeight});
}

bool MenuBar::onMouseDown(MouseEvent& event) {
    if (event.button != MouseButton::Left || !enabled()) {
        return false;
    }
    const int index = titleAt(event.position.x);
    if (index < 0) {
        return false;
    }
    if (popup_ != nullptr && popup_->isOpen() && openIndex_ == index) {
        popup_->close();
        return true;
    }
    openMenu(index);
    return true;
}

bool MenuBar::onMouseMove(MouseEvent& event) {
    const int index = titleAt(event.position.x);
    if (index != hoveredIndex_) {
        hoveredIndex_ = index;
        invalidate();
    }
    return false;
}

void MenuBar::onMouseLeave() {
    if (hoveredIndex_ == -1) {
        return;
    }
    hoveredIndex_ = -1;
    invalidate();
}

}  // namespace crui
