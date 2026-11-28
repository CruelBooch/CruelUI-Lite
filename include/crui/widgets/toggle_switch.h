#pragma once

#include <string>

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct ToggleSwitchStyle {
    Color trackOff = Color::hex(0xCBD5E1);
    Color trackOn = Color::hex(0x2563EB);
    Color thumb = Color::white();
    Color textColor = Color::hex(0x1E293B);
    Font font;
    float trackWidth = 38.0f;
    float trackHeight = 22.0f;
};

class ToggleSwitch : public Widget {
public:
    explicit ToggleSwitch(std::string text, bool checked = false);

    Signal<bool> toggled;

    void setText(std::string text);
    const std::string& text() const { return text_; }

    void setChecked(bool checked, bool notify = true);
    bool checked() const { return checked_; }

    void setStyle(const ToggleSwitchStyle& style);
    const ToggleSwitchStyle& style() const { return style_; }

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
    Animation thumbAnimation_;
    ToggleSwitchStyle style_;
    bool checked_ = false;
    bool hovered_ = false;
    bool pressed_ = false;
};

}  // namespace crui
