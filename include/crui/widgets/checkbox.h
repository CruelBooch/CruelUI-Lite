#pragma once

#include <string>

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct CheckBoxStyle {
    Color boxBackground = Color::white();
    Color boxBorder = Color::hex(0x94A3B8);
    Color checkedBackground = Color::hex(0x2563EB);
    Color checkColor = Color::white();
    Color textColor = Color::hex(0x1E293B);
    Font font;
    float cornerRadius = 4.0f;
};

class CheckBox : public Widget {
public:
    explicit CheckBox(std::string text, bool checked = false);

    Signal<bool> toggled;

    void setText(std::string text);
    const std::string& text() const { return text_; }

    void setChecked(bool checked, bool notify = true);
    bool checked() const { return checked_; }

    void setStyle(const CheckBoxStyle& style);
    const CheckBoxStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseUp(MouseEvent& event) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    bool onKeyDown(KeyEvent& event) override;
    bool onAnimationFrame(float deltaSeconds) override;
    void onCaptureLost() override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    void toggle();

    std::string text_;
    Animation checkAnimation_;
    CheckBoxStyle style_;
    bool checked_ = false;
    bool hovered_ = false;
    bool pressed_ = false;
};

}  // namespace crui
