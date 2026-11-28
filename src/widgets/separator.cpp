#include "crui/widgets/separator.h"

#include <algorithm>

namespace crui {

Separator::Separator(Orientation orientation) : orientation_(orientation) {
    setPreferredSize(orientation_ == Orientation::Horizontal ? Size{1.0f, 1.0f}
                                                              : Size{1.0f, 1.0f});
}

void Separator::setOrientation(Orientation orientation) {
    if (orientation_ == orientation) {
        return;
    }
    orientation_ = orientation;
    invalidate();
}

void Separator::setColor(Color color) {
    color_ = color;
    invalidate();
}

void Separator::setThickness(float thickness) {
    thickness_ = std::max(0.0f, thickness);
    if (orientation_ == Orientation::Horizontal) {
        setPreferredSize({1.0f, thickness_});
    } else {
        setPreferredSize({thickness_, 1.0f});
    }
    invalidate();
}

void Separator::onPaint(Painter& painter) {
    if (!color_.visible() || thickness_ <= 0.0f) {
        return;
    }
    if (orientation_ == Orientation::Horizontal) {
        const float y = (height() - thickness_) * 0.5f;
        painter.fillRect({0.0f, y, width(), thickness_}, color_);
    } else {
        const float x = (width() - thickness_) * 0.5f;
        painter.fillRect({x, 0.0f, thickness_, height()}, color_);
    }
}

}  // namespace crui
