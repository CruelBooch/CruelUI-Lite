#include "crui/widgets/spin_box.h"

#include "crui/theme.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace crui {

SpinBox::SpinBox(int value, int minimum, int maximum, int step) {
    style_.font.size = 13.0f;
    setPreferredSize({140.0f, 36.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    setRange(minimum, maximum);
    setStep(step);
    value_ = std::clamp(value, minimum_, maximum_);
}

void SpinBox::setValue(int value, bool notify) {
    const int clamped = std::clamp(value, minimum_, maximum_);
    if (clamped == value_) {
        return;
    }
    value_ = clamped;
    invalidate();
    if (notify) {
        valueChanged.emit(value_);
    }
}

void SpinBox::setRange(int minimum, int maximum) {
    if (minimum > maximum) {
        std::swap(minimum, maximum);
    }
    minimum_ = minimum;
    maximum_ = maximum;
    value_ = std::clamp(value_, minimum_, maximum_);
    invalidate();
}

void SpinBox::setStep(int step) {
    step_ = std::max(1, std::abs(step));
}

void SpinBox::setStyle(const SpinBoxStyle& style) {
    style_ = style;
    invalidate();
}

int SpinBox::partAt(Point position) const {
    if (position.x < width() - 30.0f) {
        return 0;
    }
    return position.y < height() * 0.5f ? 1 : -1;
}

void SpinBox::stepBy(int delta) {
    commitEdit();
    setValue(value_ + delta * step_);
}

void SpinBox::commitEdit() {
    if (!editing_) {
        return;
    }
    editing_ = false;
    if (!editBuffer_.empty()) {
        try {
            const int parsed = std::stoi(editBuffer_);
            setValue(parsed);
        } catch (...) {
        }
    }
    editBuffer_.clear();
    invalidate();
}

void SpinBox::onPaint(Painter& painter) {
    const float radius = std::max(
        0.0f, std::min(Theme::controlRadius(style_.cornerRadius, width(), height()),
                       std::min(width(), height()) * 0.5f));
    painter.fillRoundRect({0.0f, 0.0f, width(), height()}, radius, style_.background);

    TextStyle text;
    text.font = style_.font;
    text.color = style_.text;
    text.align = TextAlign::Left;
    text.valign = TextVAlign::Middle;
    painter.drawText(editing_ ? editBuffer_ : std::to_string(value_),
                     {12.0f, 0.0f, std::max(0.0f, width() - 46.0f), height()},
                     text);

    const float buttonLeft = width() - 30.0f;
    const Rect hoverButton{buttonLeft + 1.0f,
                           1.0f,
                           std::max(0.0f, width() - buttonLeft - 2.0f),
                           std::max(0.0f, height() - 2.0f)};
    if (hoveredPart_ == 1 || hoveredPart_ == -1) {
        // Clip the rounded hover to the corresponding half so the top/bottom
        // outer corners stay rounded instead of leaking as square rects.
        // 用半区裁剪圆角 hover，避免上方/下方外侧出现直角。
        const Rect half =
            hoveredPart_ == 1
                ? Rect{buttonLeft, 1.0f, 30.0f, std::max(0.0f, height() * 0.5f - 1.0f)}
                : Rect{buttonLeft, height() * 0.5f, 30.0f,
                       std::max(0.0f, height() * 0.5f - 1.0f)};
        const float hoverRadius = std::max(0.0f, radius - 1.0f);
        painter.save();
        if (painter.clipRect(half)) {
            // 右侧外缘保持圆角，左侧分隔线一侧保持直角。
            // Keep the outer right corners rounded; the divider side is square.
            painter.fillRoundRect(hoverButton, hoverRadius, style_.buttonHover);
            painter.fillRect({hoverButton.x, half.y, hoverRadius, half.height},
                             style_.buttonHover);
        }
        painter.restore();
    }

    // Border is painted after hover so the rounded outline stays visible.
    // 先画 hover，再描边，圆角边框不会被覆盖。
    const float frameWidth = Theme::borderWidth(hasFocus() ? 1.5f : 1.0f);
    painter.strokeRoundRect({frameWidth * 0.5f, frameWidth * 0.5f,
                             std::max(0.0f, width() - frameWidth),
                             std::max(0.0f, height() - frameWidth)},
                            std::max(0.0f, radius - frameWidth * 0.5f),
                            hasFocus() ? style_.focusBorder : style_.border,
                            frameWidth);
    painter.fillRect({buttonLeft, 1.0f, 1.0f, height() - 2.0f}, style_.border);

    const float cx = buttonLeft + 15.0f;
    painter.drawLine({cx - 4.0f, height() * 0.25f + 2.0f},
                     {cx, height() * 0.25f - 2.0f},
                     style_.arrow,
                     1.3f);
    painter.drawLine({cx, height() * 0.25f - 2.0f},
                     {cx + 4.0f, height() * 0.25f + 2.0f},
                     style_.arrow,
                     1.3f);
    painter.drawLine({cx - 4.0f, height() * 0.75f - 2.0f},
                     {cx, height() * 0.75f + 2.0f},
                     style_.arrow,
                     1.3f);
    painter.drawLine({cx, height() * 0.75f + 2.0f},
                     {cx + 4.0f, height() * 0.75f - 2.0f},
                     style_.arrow,
                     1.3f);
}

bool SpinBox::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    setFocus();
    const int part = partAt(event.position);
    if (part != 0) {
        stepBy(part);
    } else {
        commitEdit();
    }
    return true;
}

bool SpinBox::onMouseMove(MouseEvent& event) {
    const int part = partAt(event.position);
    if (part != hoveredPart_) {
        hoveredPart_ = part;
        invalidate(Rect{width() - 31.0f, 1.0f, 31.0f, std::max(0.0f, height() - 2.0f)});
    }
    return false;
}

void SpinBox::onMouseLeave() {
    if (hoveredPart_ == 0) {
        return;
    }
    hoveredPart_ = 0;
    invalidate(Rect{width() - 31.0f, 1.0f, 31.0f, std::max(0.0f, height() - 2.0f)});
}

bool SpinBox::onWheel(WheelEvent& event) {
    if (!enabled()) {
        return false;
    }
    stepBy(event.delta > 0.0f ? 1 : -1);
    return true;
}

bool SpinBox::onKeyDown(KeyEvent& event) {
    if (!enabled()) {
        return false;
    }
    if (event.key >= Key::Num0 && event.key <= Key::Num9) {
        const int digit = static_cast<int>(event.key) - static_cast<int>(Key::Num0);
        if (!editing_) {
            editing_ = true;
            editBuffer_.clear();
        }
        if (editBuffer_.size() < 6) {
            editBuffer_.push_back(static_cast<char>('0' + digit));
        }
        invalidate();
        return true;
    }
    if (event.key == Key::Backspace && editing_) {
        if (!editBuffer_.empty()) {
            editBuffer_.pop_back();
        }
        if (editBuffer_.empty()) {
            editing_ = false;
        }
        invalidate();
        return true;
    }
    if (event.key == Key::Enter) {
        commitEdit();
        return true;
    }
    if (event.key == Key::Escape && editing_) {
        editing_ = false;
        editBuffer_.clear();
        invalidate();
        return true;
    }
    if (event.key == Key::Up) {
        stepBy(1);
        return true;
    }
    if (event.key == Key::Down) {
        stepBy(-1);
        return true;
    }
    return false;
}

void SpinBox::onFocusIn() {
    invalidate();
}

void SpinBox::onFocusOut() {
    commitEdit();
    invalidate();
}

}  // namespace crui
