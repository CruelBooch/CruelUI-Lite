#include "crui/widgets/progress_bar.h"

#include <algorithm>

namespace crui {

ProgressBar::ProgressBar(float value) : value_(std::clamp(value, 0.0f, 1.0f)) {
    setPreferredSize({220.0f, 10.0f});
    fillAnimation_.snapTo(value_);
}

void ProgressBar::setValue(float value, bool notify) {
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    if (value_ == clamped) {
        return;
    }
    value_ = clamped;
    if (window() != nullptr) {
        fillAnimation_.start(clamped, 0.18f, Easing::EaseOutCubic);
        if (fillAnimation_.running()) {
            requestAnimation();
        }
    } else {
        fillAnimation_.snapTo(clamped);
    }
    invalidate();
    if (notify) {
        valueChanged.emit(value_);
    }
}

void ProgressBar::setStyle(const ProgressBarStyle& style) {
    style_ = style;
    style_.trackHeight = std::max(1.0f, style_.trackHeight);
    invalidate();
}

void ProgressBar::onPaint(Painter& painter) {
    const bool active = enabled();
    const float alpha = active ? 1.0f : 0.4f;
    const float height = std::min(style_.trackHeight, this->height());
    const float y = (this->height() - height) * 0.5f;
    const float radius = height * 0.5f;
    const float filled = std::max(0.0f, width() * fillAnimation_.value());

    painter.fillRoundRect(
        Rect{0.0f, y, width(), height},
        radius,
        style_.track.withAlpha(style_.track.a * alpha));

    if (filled > 0.5f) {
        painter.fillRoundRect(
            Rect{0.0f, y, filled, height},
            radius,
            style_.fill.withAlpha(style_.fill.a * alpha));
    }
}

bool ProgressBar::onAnimationFrame(float deltaSeconds) {
    if (!fillAnimation_.running()) {
        return false;
    }
    fillAnimation_.tick(deltaSeconds);
    return fillAnimation_.running();
}

}  // namespace crui
