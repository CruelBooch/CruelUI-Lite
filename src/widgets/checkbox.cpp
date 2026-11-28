#include "crui/widgets/checkbox.h"

#include "crui/theme.h"

#include <algorithm>
#include <utility>

namespace crui {

CheckBox::CheckBox(std::string text, bool checked)
    : text_(std::move(text)), checked_(checked) {
    style_.font.weight = 400;
    setPreferredSize({180.0f, 28.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    checkAnimation_.snapTo(checked_ ? 1.0f : 0.0f);
}

void CheckBox::setText(std::string text) {
    if (text_ == text) {
        return;
    }
    text_ = std::move(text);
    invalidate();
}

void CheckBox::setChecked(bool checked, bool notify) {
    if (checked_ == checked) {
        return;
    }
    checked_ = checked;
    if (window() != nullptr) {
        checkAnimation_.start(checked_ ? 1.0f : 0.0f, 0.16f, Easing::EaseOutCubic);
        if (checkAnimation_.running()) {
            requestAnimation();
        }
    } else {
        checkAnimation_.snapTo(checked_ ? 1.0f : 0.0f);
    }
    invalidate();
    if (notify) {
        toggled.emit(checked_);
    }
}

void CheckBox::setStyle(const CheckBoxStyle& style) {
    style_ = style;
    invalidate();
}

void CheckBox::toggle() {
    if (!enabled()) {
        return;
    }
    setChecked(!checked_, true);
}

void CheckBox::onPaint(Painter& painter) {
    const bool active = enabled();
    const float boxSize = 18.0f;
    const float boxX = 4.0f;
    const float boxY = (height() - boxSize) * 0.5f;
    const float radius = std::max(
        0.0f, std::min(Theme::smallRadius(style_.cornerRadius), boxSize * 0.5f));
    const float alpha = active ? 1.0f : 0.4f;

    const float t = checkAnimation_.value();
    auto mixColor = [](Color a, Color b, float amount) {
        return Color{a.r + (b.r - a.r) * amount,
                     a.g + (b.g - a.g) * amount,
                     a.b + (b.b - a.b) * amount,
                     a.a + (b.a - a.a) * amount};
    };
    Color boxFill = mixColor(style_.boxBackground, style_.checkedBackground, t);
    Color border = mixColor(style_.boxBorder, style_.checkedBackground, t);
    if (active && hovered_ && t < 0.5f) {
        border = style_.checkedBackground;
    }
    boxFill = boxFill.withAlpha(boxFill.a * alpha);
    border = border.withAlpha(border.a * alpha);

    painter.fillRoundRect(Rect{boxX, boxY, boxSize, boxSize}, radius, boxFill);
    painter.strokeRoundRect(Rect{boxX + 0.5f, boxY + 0.5f, boxSize - 1.0f, boxSize - 1.0f},
                            std::max(0.0f, radius - 0.5f),
                            border,
                            1.5f);

    if (t > 0.01f) {
        const Color check =
            style_.checkColor.withAlpha(style_.checkColor.a * alpha * t);
        painter.drawLine({boxX + 4.5f, boxY + 9.0f}, {boxX + 7.8f, boxY + 12.4f}, check, 2.0f);
        painter.drawLine({boxX + 7.8f, boxY + 12.4f}, {boxX + 13.8f, boxY + 5.6f}, check, 2.0f);
    }

    TextStyle textStyle;
    textStyle.font = style_.font;
    textStyle.color = style_.textColor.withAlpha(style_.textColor.a * alpha);
    textStyle.align = TextAlign::Left;
    textStyle.valign = TextVAlign::Middle;
    painter.drawText(
        text_,
        Rect{boxX + boxSize + 10.0f,
             0.0f,
             std::max(0.0f, width() - boxX - boxSize - 10.0f),
             height()},
        textStyle);

    if (active && hasFocus() && showFocusRing()) {
        painter.strokeRoundRect(Rect{boxX - 2.5f, boxY - 2.5f, boxSize + 5.0f, boxSize + 5.0f},
                                radius + 1.5f,
                                style_.checkedBackground.withAlpha(0.55f),
                                1.5f);
    }
}

bool CheckBox::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    pressed_ = true;
    invalidate();
    return true;
}

bool CheckBox::onMouseUp(MouseEvent& event) {
    if (event.button != MouseButton::Left || !pressed_) {
        return false;
    }
    const bool inside = Rect{0.0f, 0.0f, width(), height()}.contains(event.position);
    pressed_ = false;
    if (inside) {
        toggle();
    } else {
        invalidate();
    }
    return true;
}

void CheckBox::onMouseEnter() {
    if (!enabled() || hovered_) {
        return;
    }
    hovered_ = true;
    invalidate();
}

void CheckBox::onMouseLeave() {
    if (!hovered_ && !pressed_) {
        return;
    }
    hovered_ = false;
    pressed_ = false;
    invalidate();
}

bool CheckBox::onKeyDown(KeyEvent& event) {
    if (!enabled() || event.repeat) {
        return false;
    }
    if (event.key == Key::Space) {
        toggle();
        return true;
    }
    return false;
}

bool CheckBox::onAnimationFrame(float deltaSeconds) {
    if (!checkAnimation_.running()) {
        return false;
    }
    checkAnimation_.tick(deltaSeconds);
    return checkAnimation_.running();
}

void CheckBox::onCaptureLost() {
    pressed_ = false;
    invalidate();
}

void CheckBox::onFocusIn() {
    invalidate();
}

void CheckBox::onFocusOut() {
    invalidate();
}

}  // namespace crui
