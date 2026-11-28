#include "crui/widgets/radio_button.h"

#include <algorithm>
#include <utility>

namespace crui {

RadioButton::RadioButton(std::string text, int group, bool checked)
    : text_(std::move(text)), group_(group), checked_(checked) {
    style_.font.weight = 400;
    setPreferredSize({180.0f, 28.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    selectionAnimation_.snapTo(checked_ ? 1.0f : 0.0f);
}

void RadioButton::setText(std::string text) {
    if (text_ == text) {
        return;
    }
    text_ = std::move(text);
    invalidate();
}

void RadioButton::setChecked(bool checked, bool notify) {
    if (checked_ == checked) {
        return;
    }
    if (checked) {
        uncheckGroup();
    }
    checked_ = checked;
    if (window() != nullptr) {
        selectionAnimation_.start(checked_ ? 1.0f : 0.0f, 0.16f, Easing::EaseOutCubic);
        if (selectionAnimation_.running()) {
            requestAnimation();
        }
    } else {
        selectionAnimation_.snapTo(checked_ ? 1.0f : 0.0f);
    }
    invalidate();
    if (notify) {
        toggled.emit(checked_);
    }
}

void RadioButton::setGroup(int group) {
    if (group_ == group) {
        return;
    }
    group_ = group;
    if (checked_) {
        uncheckGroup();
    }
    invalidate();
}

void RadioButton::setStyle(const RadioButtonStyle& style) {
    style_ = style;
    invalidate();
}

void RadioButton::uncheckGroup() {
    Widget* owner = parent();
    if (owner == nullptr) {
        return;
    }
    for (const std::unique_ptr<Widget>& child : owner->children()) {
        auto* radio = dynamic_cast<RadioButton*>(child.get());
        if (radio != nullptr && radio != this && radio->group_ == group_ &&
            radio->checked_) {
            radio->setChecked(false, true);
        }
    }
}

void RadioButton::select() {
    if (checked_) {
        return;
    }
    setChecked(true, true);
}

void RadioButton::onPaint(Painter& painter) {
    const bool active = enabled();
    const float circleSize = 18.0f;
    // Keep the focus ring inside the widget bounds. Controls frequently sit
    // flush against a parent's left edge; painting the ring outside would be
    // clipped by the parent even when the control itself opts out of clipping.
    const float circleX = 4.0f;
    const float circleY = (height() - circleSize) * 0.5f;
    const float centerX = circleX + circleSize * 0.5f;
    const float centerY = circleY + circleSize * 0.5f;
    const float alpha = active ? 1.0f : 0.4f;

    const float t = selectionAnimation_.value();
    auto mixColor = [](Color a, Color b, float amount) {
        return Color{a.r + (b.r - a.r) * amount,
                     a.g + (b.g - a.g) * amount,
                     a.b + (b.b - a.b) * amount,
                     a.a + (b.a - a.a) * amount};
    };
    Color background = mixColor(style_.circleBackground, style_.checkedBackground, t);
    Color border = mixColor(style_.circleBorder, style_.checkedBackground, t);
    if (active && hovered_ && t < 0.5f) {
        border = style_.checkedBackground;
    }
    background = background.withAlpha(background.a * alpha);
    border = border.withAlpha(border.a * alpha);

    painter.fillCircle({centerX, centerY}, circleSize * 0.5f, background);
    painter.strokeCircle(
        {centerX, centerY}, circleSize * 0.5f, border, style_.ringWidth);

    if (t > 0.01f) {
        const Color dot = style_.dot.withAlpha(style_.dot.a * alpha * t);
        painter.fillCircle({centerX, centerY}, 5.0f * t, dot);
    }

    TextStyle textStyle;
    textStyle.font = style_.font;
    textStyle.color = style_.textColor.withAlpha(style_.textColor.a * alpha);
    textStyle.align = TextAlign::Left;
    textStyle.valign = TextVAlign::Middle;
    painter.drawText(
        text_,
        Rect{circleX + circleSize + 10.0f,
             0.0f,
             std::max(0.0f, width() - circleX - circleSize - 10.0f),
             height()},
        textStyle);

    if (active && hasFocus() && showFocusRing()) {
        painter.strokeCircle({centerX, centerY},
                             circleSize * 0.5f + 3.0f,
                             style_.checkedBackground.withAlpha(0.55f),
                             1.5f);
    }
}

bool RadioButton::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    pressed_ = true;
    invalidate();
    return true;
}

bool RadioButton::onMouseUp(MouseEvent& event) {
    if (event.button != MouseButton::Left || !pressed_) {
        return false;
    }
    const bool inside = Rect{0.0f, 0.0f, width(), height()}.contains(event.position);
    pressed_ = false;
    if (inside) {
        select();
    } else {
        invalidate();
    }
    return true;
}

void RadioButton::onMouseEnter() {
    if (!enabled() || hovered_) {
        return;
    }
    hovered_ = true;
    invalidate();
}

void RadioButton::onMouseLeave() {
    if (!hovered_ && !pressed_) {
        return;
    }
    hovered_ = false;
    pressed_ = false;
    invalidate();
}

bool RadioButton::onKeyDown(KeyEvent& event) {
    if (!enabled() || event.repeat) {
        return false;
    }
    if (event.key == Key::Space) {
        select();
        return true;
    }
    return false;
}

bool RadioButton::onAnimationFrame(float deltaSeconds) {
    if (!selectionAnimation_.running()) {
        return false;
    }
    selectionAnimation_.tick(deltaSeconds);
    return selectionAnimation_.running();
}

void RadioButton::onCaptureLost() {
    pressed_ = false;
    invalidate();
}

void RadioButton::onFocusIn() {
    invalidate();
}

void RadioButton::onFocusOut() {
    invalidate();
}

}  // namespace crui
