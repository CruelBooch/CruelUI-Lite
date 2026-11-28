#include "crui/widgets/label.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "crui/window.h"

namespace crui {

Label::Label(std::string text, float fontSize, int weight) : text_(std::move(text)) {
    setDragTransparent(true);
    style_.font.family = "Segoe UI";
    style_.font.size = fontSize;
    style_.font.weight = weight;
    style_.color = Color::hex(0x1E293B);
    setPreferredSize({180.0f, std::max(12.0f, fontSize * 1.7f)});
}

void Label::setText(std::string text) {
    if (text_ == text) {
        return;
    }
    text_ = std::move(text);
    invalidate();
}

void Label::setTextStyle(const TextStyle& style) {
    style_ = style;
    invalidate();
}

void Label::setColor(Color color) {
    style_.color = color;
    invalidate();
}

void Label::setAlign(TextAlign align, TextVAlign valign) {
    style_.align = align;
    style_.valign = valign;
    invalidate();
}

void Label::setWrap(bool wrap) {
    style_.wrap = wrap;
    invalidate();
}

Size Label::sizeHint() const {
    Size hint = Widget::sizeHint();
    if (!autoWidth() && !autoHeight()) {
        return hint;
    }

    Size measured;
    Window* owner = window();
    if (owner != nullptr) {
        measured = owner->measureText(text_, style_.font);
    }
    if (measured.height <= 0.0f) {
        measured.height = style_.font.size * 1.4f;
    }
    if (measured.width <= 0.0f) {
        measured.width = static_cast<float>(text_.size()) * style_.font.size * 0.6f;
    }

    if (autoWidth()) {
        hint.width = measured.width + 2.0f;
    }
    if (autoHeight()) {
        int lines = 1;
        for (char character : text_) {
            if (character == '\n') {
                ++lines;
            }
        }
        if (style_.wrap && hint.width > 1.0f && measured.width > hint.width) {
            lines = std::max(lines,
                             static_cast<int>(std::ceil(measured.width / hint.width)));
        }
        hint.height = measured.height * static_cast<float>(lines);
    }
    return hint;
}

void Label::onPaint(Painter& painter) {
    painter.drawText(text_, Rect{0.0f, 0.0f, width(), height()}, style_);
}

}  // namespace crui
