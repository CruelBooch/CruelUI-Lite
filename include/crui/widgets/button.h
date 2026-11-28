#pragma once

#include <string>

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct ButtonStyle {
    Color background = Color::hex(0x2563EB);
    Color hoverBackground = Color::hex(0x1D4ED8);
    Color pressedBackground = Color::hex(0x1E40AF);
    Color textColor = Color::white();
    Color borderColor = Color::transparent();
    float borderWidth = 0.0f;
    float cornerRadius = 8.0f;
    Font font;
};

class Button : public Widget {
public:
    explicit Button(std::string text);

    Signal<> clicked;

    void setText(std::string text);
    const std::string& text() const { return text_; }

    void setStyle(const ButtonStyle& style);
    const ButtonStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseUp(MouseEvent& event) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    bool onKeyDown(KeyEvent& event) override;
    void onFocusIn() override;
    void onFocusOut() override;
    bool onAnimationFrame(float deltaSeconds) override;
    void onCaptureLost() override;

private:
    std::string text_;
    ButtonStyle style_;
    Animation hoverAnimation_;
    Animation pressAnimation_;
    bool hovered_ = false;
    bool pressed_ = false;
};

}  // namespace crui
