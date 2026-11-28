#pragma once

#include <string>

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct RadioButtonStyle {
    Color circleBackground = Color::white();
    Color circleBorder = Color::hex(0x94A3B8);
    Color checkedBackground = Color::hex(0x2563EB);
    Color dot = Color::white();
    Color textColor = Color::hex(0x1E293B);
    Font font;
    float ringWidth = 1.5f;
};

class RadioButton : public Widget {
public:
    explicit RadioButton(std::string text, int group = 0, bool checked = false);

    Signal<bool> toggled;

    void setText(std::string text);
    const std::string& text() const { return text_; }

    void setChecked(bool checked, bool notify = true);
    bool checked() const { return checked_; }

    void setGroup(int group);
    int group() const { return group_; }

    void setStyle(const RadioButtonStyle& style);
    const RadioButtonStyle& style() const { return style_; }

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
    void select();
    void uncheckGroup();

    std::string text_;
    Animation selectionAnimation_;
    RadioButtonStyle style_;
    int group_ = 0;
    bool checked_ = false;
    bool hovered_ = false;
    bool pressed_ = false;
};

}  // namespace crui
