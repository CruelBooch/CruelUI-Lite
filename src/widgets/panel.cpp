#include "crui/widgets/panel.h"

#include <algorithm>

#include "crui/painter.h"
#include "crui/theme.h"

namespace crui {

Panel::Panel() {
    setPreferredSize({200.0f, 120.0f});
    setDragTransparent(true);
}

void Panel::onPaint(Painter& painter) {
    const float radius = std::max(
        0.0f, std::min({Theme::cardRadius(cornerRadius_), width() * 0.5f, height() * 0.5f}));
    const float borderWidth = Theme::borderWidth(borderWidth_);
    if (background_.visible()) {
        painter.fillRoundRect(Rect{0.0f, 0.0f, width(), height()}, radius, background_);
    }

    if (borderColor_.visible() && borderWidth > 0.0f) {
        const float inset = borderWidth * 0.5f;
        const Rect borderRect{inset, inset, std::max(0.0f, width() - borderWidth),
                              std::max(0.0f, height() - borderWidth)};
        painter.strokeRoundRect(borderRect,
                                std::max(0.0f, radius - inset),
                                borderColor_,
                                borderWidth);
    }
}

}  // namespace crui
