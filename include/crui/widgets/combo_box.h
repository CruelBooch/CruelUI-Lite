#pragma once

#include <string>
#include <vector>

#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

class Popup;

struct ComboBoxStyle {
    Color background = Color::hex(0x0A111E);
    Color hoverBackground = Color::hex(0x142033);
    Color border = Color::hex(0x34465F);
    Color focusBorder = Color::hex(0x5B8CFF);
    Color text = Color::hex(0xE7EEFB);
    Color placeholder = Color::hex(0x5D6D89);
    Color arrow = Color::hex(0x8A9AB7);
    Color itemHover = Color::hex(0x17233A);
    Color itemSelected = Color::hex(0x1D2B47);
    Font font;
    float cornerRadius = 9.0f;
};

class ComboBox final : public Widget {
public:
    ComboBox();
    ~ComboBox() override;

    Signal<int> selectionChanged;

    void addItem(std::string text);
    void setItems(std::vector<std::string> items);
    const std::vector<std::string>& items() const { return items_; }
    void clearItems();

    int currentIndex() const { return current_; }
    void setCurrentIndex(int index, bool notify = true);
    std::string currentText() const;

    void setPlaceholder(std::string text);
    const std::string& placeholder() const { return placeholder_; }

    void setStyle(const ComboBoxStyle& style);
    const ComboBoxStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseUp(MouseEvent& event) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    bool onKeyDown(KeyEvent& event) override;
    void onCaptureLost() override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    bool ensurePopup();
    void rebuildPopup();
    void openPopup();
    void closePopup();

    std::vector<std::string> items_;
    std::string placeholder_;
    ComboBoxStyle style_;
    Popup* popup_ = nullptr;
    int current_ = -1;
    bool hovered_ = false;
    bool pressed_ = false;
};

}  // namespace crui
