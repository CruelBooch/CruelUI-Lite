#include "crui/widgets/toggle_switch.h"

#include <algorithm>
#include <utility>

namespace crui {

ToggleSwitch::ToggleSwitch(std::string text, bool checked)
    : text_(std::move(text)), checked_(checked) {
    style_.font.weight = 500;
    setPreferredSize({180.0f, 28.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    thumbAnimation_.snapTo(checked_ ? 1.0f : 0.0f);
}

void ToggleSwitch::setText(std::string text) {
    if (text_ == text) {
        return;
    }
    text_ = std::move(text);
    invalidate();
}

void ToggleSwitch::setChecked(bool checked, bool notify) {
    if (checked_ == checked) {
        return;
    }
    checked_ = checked;
    if (window() != nullptr) {
        thumbAnimation_.start(checked_ ? 1.0f : 0.0f, 0.18f, Easing::EaseOutCubic);
        if (thumbAnimation_.running()) {
            requestAnimation();
        }
    } else {
        thumbAnimation_.snapTo(checked_ ? 1.0f : 0.0f);
    }
    invalidate();
    if (notify) {
        toggled.emit(checked_);
    }
}

void ToggleSwitch::setStyle(const ToggleSwitchStyle& style) {
    style_ = style;
    style_.trackWidth = std::max(24.0f, style_.trackWidth);
    style_.trackHeight = std::max(14.0f, style_.trackHeight);
    invalidate();
}

void ToggleSwitch::toggle() {
    if (!enabled()) {
        return;
    }
    setChecked(!checked_, true);
}

void ToggleSwitch::onPaint(Painter& painter) {
    const bool active = enabled();
    const float alpha = active ? 1.0f : 0.4f;
    const float trackWidth = style_.trackWidth;
    const float trackHeight = std::min(style_.trackHeight, height());
    const float trackX = 4.0f;
    const float trackY = (height() - trackHeight) * 0.5f;
    const float radius = trackHeight * 0.5f;
    const float padding = 3.0f;
    const float thumbRadius = std::max(2.0f, radius - padding);
    const float t = thumbAnimation_.value();
    const float offX = trackX + radius;
    const float onX = trackX + trackWidth - radius;
    const float thumbX = offX + (onX - offX) * t;
    const float thumbY = trackY + radius;

    auto mixColor = [](Color a, Color b, float amount) {
        return Color{a.r + (b.r - a.r) * amount,
                     a.g + (b.g - a.g) * amount,
                     a.b + (b.b - a.b) * amount,
                     a.a + (b.a - a.a) * amount};
    };
    Color track = mixColor(style_.trackOff, style_.trackOn, t);
    track = track.withAlpha(track.a * alpha);

    painter.fillRoundRect(
        Rect{trackX, trackY, trackWidth, trackHeight}, radius, track);

    const Color thumb = style_.thumb.withAlpha(style_.thumb.a * alpha);
    painter.fillCircle({thumbX, thumbY}, thumbRadius, thumb);

    TextStyle textStyle;
    textStyle.font = style_.font;
    textStyle.color = style_.textColor.withAlpha(style_.textColor.a * alpha);
    textStyle.align = TextAlign::Left;
    textStyle.valign = TextVAlign::Middle;
    painter.drawText(
        text_,
        Rect{trackX + trackWidth + 10.0f,
             0.0f,
             std::max(0.0f, width() - trackX - trackWidth - 10.0f),
             height()},
        textStyle);

    if (active && hasFocus() && showFocusRing()) {
        painter.strokeRoundRect(
            Rect{trackX - 2.5f,
                 trackY - 2.5f,
                 trackWidth + 5.0f,
                 trackHeight + 5.0f},
            radius + 1.5f,
            style_.trackOn.withAlpha(0.55f),
            1.5f);
    } else if (active && hovered_) {
        painter.strokeRoundRect(
            Rect{trackX - 1.5f,
                 trackY - 1.5f,
                 trackWidth + 3.0f,
                 trackHeight + 3.0f},
            radius + 1.0f,
            style_.trackOn.withAlpha(0.35f),
            1.0f);
    }
}

bool ToggleSwitch::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    pressed_ = true;
    invalidate();
    return true;
}

bool ToggleSwitch::onMouseUp(MouseEvent& event) {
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

void ToggleSwitch::onMouseEnter() {
    if (!enabled() || hovered_) {
        return;
    }
    hovered_ = true;
    invalidate();
}

void ToggleSwitch::onMouseLeave() {
    if (!hovered_ && !pressed_) {
        return;
    }
    hovered_ = false;
    pressed_ = false;
    invalidate();
}

bool ToggleSwitch::onKeyDown(KeyEvent& event) {
    if (!enabled() || event.repeat) {
        return false;
    }
    if (event.key == Key::Space) {
        toggle();
        return true;
    }
    return false;
}

bool ToggleSwitch::onAnimationFrame(float deltaSeconds) {
    if (!thumbAnimation_.running()) {
        return false;
    }
    thumbAnimation_.tick(deltaSeconds);
    return thumbAnimation_.running();
}

void ToggleSwitch::onCaptureLost() {
    pressed_ = false;
    invalidate();
}

void ToggleSwitch::onFocusIn() {
    invalidate();
}

void ToggleSwitch::onFocusOut() {
    invalidate();
}

}  // namespace crui
