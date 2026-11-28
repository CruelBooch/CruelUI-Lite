#include "crui/widgets/slider.h"

#include <algorithm>

namespace crui {

Slider::Slider(float value) {
    setPreferredSize({200.0f, 30.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::SizeHorizontal);
    value_ = std::clamp(value, 0.0f, 1.0f);
}

void Slider::setValue(float value, bool notify) {
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    invalidate();
    if (notify) {
        valueChanged.emit(value_);
    }
}

void Slider::setStyle(const SliderStyle& style) {
    style_ = style;
    style_.trackHeight = std::max(1.0f, style_.trackHeight);
    style_.thumbRadius = std::max(2.0f, style_.thumbRadius);
    invalidate();
}

void Slider::onPaint(Painter& painter) {
    const float radius = style_.thumbRadius;
    // Leave room for the focus ring so a slider flush with its parent's left
    // edge does not get its thumb outline clipped.
    const float trackX = radius + 4.0f;
    const float trackWidth = width() - (radius + 4.0f) * 2.0f;
    if (trackWidth <= 0.0f) {
        return;
    }

    const bool active = enabled();
    const float alpha = active ? 1.0f : 0.4f;
    const float trackHeight = std::min(style_.trackHeight, height());
    const float centerY = height() * 0.5f;

    const Color track = style_.track.withAlpha(style_.track.a * alpha);
    const Color fill = style_.fill.withAlpha(style_.fill.a * alpha);
    const Color thumb = style_.thumb.withAlpha(style_.thumb.a * alpha);
    const Color thumbBorder = style_.thumbBorder.withAlpha(style_.thumbBorder.a * alpha);

    painter.fillRoundRect(Rect{trackX, centerY - trackHeight * 0.5f, trackWidth, trackHeight},
                          trackHeight * 0.5f,
                          track);

    const float thumbX = trackX + value_ * trackWidth;
    const float filledWidth = thumbX - trackX;
    if (filledWidth > 0.5f) {
        painter.fillRoundRect(Rect{trackX, centerY - trackHeight * 0.5f, filledWidth, trackHeight},
                              trackHeight * 0.5f,
                              fill);
    }

    const float thumbRadius = (hovered_ || dragging_) ? radius + 1.0f : radius;
    painter.fillCircle({thumbX, centerY}, thumbRadius, thumb);
    painter.strokeCircle({thumbX, centerY}, thumbRadius, thumbBorder, 2.0f);

    if (active && hasFocus() && showFocusRing()) {
        painter.strokeCircle({thumbX, centerY}, thumbRadius + 3.0f, fill.withAlpha(0.45f), 1.5f);
    }
}

void Slider::updateFromPosition(float x) {
    const float trackX = style_.thumbRadius + 4.0f;
    const float trackWidth =
        std::max(1.0f, width() - (style_.thumbRadius + 4.0f) * 2.0f);
    setValue((x - trackX) / trackWidth, true);
}

bool Slider::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    dragging_ = true;
    updateFromPosition(event.position.x);
    return true;
}

bool Slider::onMouseMove(MouseEvent& event) {
    if (!dragging_) {
        return false;
    }
    updateFromPosition(event.position.x);
    return true;
}

bool Slider::onMouseUp(MouseEvent& event) {
    if (event.button != MouseButton::Left || !dragging_) {
        return false;
    }
    dragging_ = false;
    updateFromPosition(event.position.x);
    return true;
}

void Slider::onMouseEnter() {
    if (!enabled() || hovered_) {
        return;
    }
    hovered_ = true;
    invalidate();
}

void Slider::onMouseLeave() {
    if (!hovered_) {
        return;
    }
    hovered_ = false;
    invalidate();
}

bool Slider::onKeyDown(KeyEvent& event) {
    if (!enabled() || event.repeat) {
        return false;
    }

    switch (event.key) {
        case Key::Left:
        case Key::Down:
            setValue(value_ - 0.05f, true);
            return true;
        case Key::Right:
        case Key::Up:
            setValue(value_ + 0.05f, true);
            return true;
        case Key::Home:
            setValue(0.0f, true);
            return true;
        case Key::End:
            setValue(1.0f, true);
            return true;
        default:
            return false;
    }
}

void Slider::onCaptureLost() {
    dragging_ = false;
    invalidate();
}

void Slider::onFocusIn() {
    invalidate();
}

void Slider::onFocusOut() {
    invalidate();
}

}  // namespace crui
