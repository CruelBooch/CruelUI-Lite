#include "crui/widgets/button.h"

#include "crui/theme.h"

#include <algorithm>
#include <utility>

namespace crui {
namespace {

Color mixColor(Color from, Color to, float amount) {
    const float t = std::clamp(amount, 0.0f, 1.0f);
    return {from.r + (to.r - from.r) * t,
            from.g + (to.g - from.g) * t,
            from.b + (to.b - from.b) * t,
            from.a + (to.a - from.a) * t};
}

}  // namespace

Button::Button(std::string text) : text_(std::move(text)) {
    style_.font.weight = 600;
    setPreferredSize({128.0f, 38.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    hoverAnimation_.snapTo(0.0f);
    pressAnimation_.snapTo(0.0f);
}

void Button::setText(std::string text) {
    if (text_ == text) {
        return;
    }
    text_ = std::move(text);
    invalidate();
}

void Button::setStyle(const ButtonStyle& style) {
    style_ = style;
    invalidate();
}

void Button::onPaint(Painter& painter) {
    const float radius = std::max(
        0.0f, std::min({Theme::controlRadius(style_.cornerRadius, width(), height()),
                        width() * 0.5f, height() * 0.5f}));
    const bool active = enabled();

    Color background = mixColor(style_.background,
                                style_.hoverBackground,
                                hoverAnimation_.value());
    background = mixColor(background,
                          style_.pressedBackground,
                          pressAnimation_.value());
    if (!active) {
        background = background.withAlpha(background.a * 0.4f);
    }

    painter.fillRoundRect(Rect{0.0f, 0.0f, width(), height()}, radius, background);

    const float borderWidth = Theme::borderWidth(style_.borderWidth);
    if (style_.borderColor.visible() && borderWidth > 0.0f) {
        const float inset = borderWidth * 0.5f;
        painter.strokeRoundRect(Rect{inset, inset, std::max(0.0f, width() - borderWidth),
                                     std::max(0.0f, height() - borderWidth)},
                                std::max(0.0f, radius - inset),
                                active ? style_.borderColor
                                       : style_.borderColor.withAlpha(style_.borderColor.a * 0.4f),
                                borderWidth);
    }

    TextStyle textStyle;
    textStyle.font = style_.font;
    textStyle.color = active ? style_.textColor : style_.textColor.withAlpha(style_.textColor.a * 0.45f);
    textStyle.align = TextAlign::Center;
    textStyle.valign = TextVAlign::Middle;
    painter.drawText(text_, Rect{10.0f, 0.0f, std::max(0.0f, width() - 20.0f), height()}, textStyle);

    if (active && hasFocus() && showFocusRing()) {
        const float ringWidth = 1.5f;
        painter.strokeRoundRect(Rect{2.0f, 2.0f, std::max(0.0f, width() - 4.0f),
                                     std::max(0.0f, height() - 4.0f)},
                                std::max(0.0f, radius - 2.0f),
                                style_.textColor.withAlpha(0.55f),
                                ringWidth);
    }
}

bool Button::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    pressed_ = true;
    pressAnimation_.start(1.0f, 0.07f, Easing::EaseOutCubic);
    if (pressAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
    return true;
}

bool Button::onMouseUp(MouseEvent& event) {
    if (event.button != MouseButton::Left) {
        return false;
    }
    if (!pressed_) {
        return false;
    }
    pressed_ = false;
    pressAnimation_.start(0.0f, 0.12f, Easing::EaseOutCubic);
    if (pressAnimation_.running()) {
        requestAnimation();
    }
    const bool inside = Rect{0.0f, 0.0f, width(), height()}.contains(event.position);
    invalidate();
    if (inside && enabled()) {
        clicked.emit();
    }
    return true;
}

void Button::onMouseEnter() {
    if (!enabled() || hovered_) {
        return;
    }
    hovered_ = true;
    hoverAnimation_.start(1.0f, 0.12f, Easing::EaseOutCubic);
    if (hoverAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
}

void Button::onMouseLeave() {
    if (!hovered_ && !pressed_) {
        return;
    }
    hovered_ = false;
    pressed_ = false;
    hoverAnimation_.start(0.0f, 0.12f, Easing::EaseOutCubic);
    pressAnimation_.start(0.0f, 0.1f, Easing::EaseOutCubic);
    if (hoverAnimation_.running() || pressAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
}

bool Button::onKeyDown(KeyEvent& event) {
    if (!enabled() || event.repeat) {
        return false;
    }
    if (event.key == Key::Enter || event.key == Key::Space) {
        clicked.emit();
        return true;
    }
    return false;
}

void Button::onFocusIn() {
    invalidate();
}

void Button::onFocusOut() {
    invalidate();
}

bool Button::onAnimationFrame(float deltaSeconds) {
    bool active = false;
    if (hoverAnimation_.running()) {
        hoverAnimation_.tick(deltaSeconds);
        active = true;
    }
    if (pressAnimation_.running()) {
        pressAnimation_.tick(deltaSeconds);
        active = true;
    }
    return active;
}

void Button::onCaptureLost() {
    pressed_ = false;
    pressAnimation_.start(0.0f, 0.1f, Easing::EaseOutCubic);
    if (pressAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
}

}  // namespace crui
