#pragma once

#include <functional>
#include <string>
#include <vector>

#include "crui/painter.h"
#include "crui/widget.h"

namespace crui {

class Popup;

struct MenuBarItem {
    std::string text;
    std::function<void()> action;
    bool separator = false;
    bool enabled = true;
    bool checked = false;
};

struct MenuBarMenu {
    std::string text;
    std::vector<MenuBarItem> items;
};

struct MenuBarStyle {
    Color background = Color::hex(0x0D1422);
    Color hoverBackground = Color::hex(0x17233A);
    Color text = Color::hex(0xC4D1E6);
    Color activeText = Color::hex(0xEAF1FF);
    Color separator = Color::hex(0x1E2B42);
    Font font;
};

class MenuBar final : public Widget {
public:
    MenuBar();

    void addMenu(std::string text, std::vector<MenuBarItem> items);
    void clearMenus();
    const std::vector<MenuBarMenu>& menus() const { return menus_; }

    void setStyle(const MenuBarStyle& style);

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseMove(MouseEvent& event) override;
    void onMouseLeave() override;

private:
    float titleWidth(std::size_t index) const;
    Rect titleRect(std::size_t index) const;
    int titleAt(float x) const;
    bool ensurePopup();
    void openMenu(int index);

    std::vector<MenuBarMenu> menus_;
    MenuBarStyle style_;
    Popup* popup_ = nullptr;
    int openIndex_ = -1;
    int hoveredIndex_ = -1;
};

}  // namespace crui
