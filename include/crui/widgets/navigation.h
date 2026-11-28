#pragma once

#include <string>
#include <vector>

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

enum class NavigationOrientation {
    Vertical,
    Horizontal,
};

struct NavigationItem {
    std::string text;
    std::string icon;
};

struct NavigationStyle {
    Color background = Color::transparent();
    Color indicator = Color::hex(0x5B8CFF);
    Color itemHover = Color::hex(0x17233A);
    Color text = Color::hex(0xC4D1E6);
    Color selectedText = Color::white();
    Color disabledText = Color::hex(0x5D6D89);
    Font font;
    Font iconFont;
    float iconSize = 16.0f;
    float iconGap = 8.0f;
    float itemPadding = 14.0f;
    float cornerRadius = 10.0f;
    float itemHeight = 38.0f;
    float spacing = 7.0f;
    float horizontalPadding = 16.0f;
    // Optional outer track for horizontal navigation. Insets items by
    // trackPadding and draws a rounded container behind the indicator.
    Color trackBackground = Color::hex(0x0B1526);
    Color trackBorder = Color::hex(0x223552);
    float trackBorderWidth = 1.0f;
    float trackPadding = 5.0f;
    float trackCornerRadius = 13.0f;
    float minWidth = 200.0f;
    float collapsedWidth = 56.0f;
    Insets margin;
    TextAlign textAlign = TextAlign::Center;

    NavigationStyle() {
        iconFont.family = "Segoe Fluent Icons";
        iconFont.size = 16.0f;
    }
};

// A vertical or horizontal navigation list with an animated rounded selection
// indicator. Items are self-drawn; no child buttons are created.
class Navigation final : public Widget {
public:
    explicit Navigation(NavigationOrientation orientation = NavigationOrientation::Vertical);

    Signal<int> selectionChanged;

    void setOrientation(NavigationOrientation orientation);
    NavigationOrientation orientation() const { return orientation_; }

    void addItem(std::string text);
    void addEntry(NavigationItem item);
    void setItems(std::vector<std::string> items);
    void setEntries(std::vector<NavigationItem> items);
    void setItemIcon(int index, std::string icon);
    const std::vector<NavigationItem>& items() const { return items_; }

    void setCollapsed(bool collapsed);
    bool collapsed() const { return collapsed_; }

    int selectedIndex() const { return selected_; }
    void setSelectedIndex(int index, bool notify = true);

    void setStyle(const NavigationStyle& style);
    const NavigationStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseMove(MouseEvent& event) override;
    void onMouseLeave() override;
    bool onKeyDown(KeyEvent& event) override;
    bool onAnimationFrame(float deltaSeconds) override;
    void onResize(Size size) override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    float itemWidth(int index) const;
    Rect itemRect(int index) const;
    int itemAt(Point position) const;
    void updatePreferredSize();
    void refreshIndicator(bool animate);

    NavigationOrientation orientation_ = NavigationOrientation::Vertical;
    NavigationStyle style_;
    std::vector<NavigationItem> items_;
    bool collapsed_ = false;
    int selected_ = 0;
    int hovered_ = -1;
    Rect indicator_;
    Rect animationFrom_;
    Rect animationTo_;
    Animation indicatorAnimation_;
    Animation focusAnimation_;
    bool keyboardFocus_ = false;
    bool indicatorValid_ = false;
};

}  // namespace crui
