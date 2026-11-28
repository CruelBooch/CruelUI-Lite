#include "crui/widgets/navigation.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "crui/window.h"
#include "crui/theme.h"

namespace crui {
namespace {

Rect lerpRect(const Rect& from, const Rect& to, float amount) {
    // Keep the overshoot from EaseOutBack so the indicator has a soft bounce.
    const float t = std::max(0.0f, amount);
    return {from.x + (to.x - from.x) * t,
            from.y + (to.y - from.y) * t,
            from.width + (to.width - from.width) * t,
            from.height + (to.height - from.height) * t};
}

}  // namespace

Navigation::Navigation(NavigationOrientation orientation)
    : orientation_(orientation) {
    style_.font.size = 12.0f;
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    updatePreferredSize();
}

void Navigation::setOrientation(NavigationOrientation orientation) {
    if (orientation_ == orientation) {
        return;
    }
    orientation_ = orientation;
    indicatorValid_ = false;
    updatePreferredSize();
    refreshIndicator(false);
    invalidate();
}

void Navigation::addItem(std::string text) {
    addEntry({std::move(text), {}});
}

void Navigation::addEntry(NavigationItem item) {
    items_.push_back(std::move(item));
    if (selected_ < 0 || selected_ >= static_cast<int>(items_.size())) {
        selected_ = 0;
    }
    indicatorValid_ = false;
    updatePreferredSize();
    refreshIndicator(false);
    invalidate();
}

void Navigation::setItems(std::vector<std::string> items) {
    std::vector<NavigationItem> entries;
    entries.reserve(items.size());
    for (std::string& item : items) {
        entries.push_back({std::move(item), {}});
    }
    setEntries(std::move(entries));
}

void Navigation::setEntries(std::vector<NavigationItem> items) {
    items_ = std::move(items);
    selected_ = items_.empty() ? -1 : 0;
    hovered_ = -1;
    indicatorValid_ = false;
    updatePreferredSize();
    refreshIndicator(false);
    invalidate();
}

void Navigation::setItemIcon(int index, std::string icon) {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return;
    }
    items_[static_cast<std::size_t>(index)].icon = std::move(icon);
    updatePreferredSize();
    invalidate();
}

void Navigation::setCollapsed(bool collapsed) {
    if (orientation_ != NavigationOrientation::Vertical || collapsed_ == collapsed) {
        return;
    }
    collapsed_ = collapsed;
    indicatorValid_ = false;
    updatePreferredSize();
    refreshIndicator(false);
    invalidate();
}

void Navigation::setSelectedIndex(int index, bool notify) {
    if (items_.empty()) {
        return;
    }
    // -1 表示清除选中，用于多个分组导航共享同一页面选择。
    // -1 clears the selection, used when several grouped navigations share one
    // page selection.
    if (index < 0) {
        if (selected_ == -1 && !indicatorValid_) {
            return;
        }
        selected_ = -1;
        indicatorValid_ = false;
        invalidate();
        if (notify) {
            selectionChanged.emit(-1);
        }
        return;
    }
    index = std::clamp(index, 0, static_cast<int>(items_.size()) - 1);
    if (index == selected_ && indicatorValid_) {
        return;
    }
    const bool changed = index != selected_;
    selected_ = index;
    refreshIndicator(changed);
    invalidate();
    if (changed && notify) {
        selectionChanged.emit(selected_);
    }
}

void Navigation::setStyle(const NavigationStyle& style) {
    style_ = style;
    updatePreferredSize();
    indicatorValid_ = false;
    refreshIndicator(false);
    invalidate();
}

float Navigation::itemWidth(int index) const {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return 0.0f;
    }
    if (orientation_ == NavigationOrientation::Vertical) {
        return std::max(1.0f, width() - style_.margin.left - style_.margin.right);
    }
    const NavigationItem& item = items_[static_cast<std::size_t>(index)];
    float measured = static_cast<float>(item.text.size()) * 12.0f;
    if (window() != nullptr) {
        measured = window()->measureText(item.text, style_.font).width;
    }
    if (!item.icon.empty()) {
        measured += style_.iconSize + style_.iconGap;
    }
    return std::max(48.0f, measured + style_.horizontalPadding * 2.0f);
}

Rect Navigation::itemRect(int index) const {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return {};
    }
    if (orientation_ == NavigationOrientation::Vertical) {
        return {style_.margin.left,
                style_.margin.top +
                    static_cast<float>(index) * (style_.itemHeight + style_.spacing),
                itemWidth(index),
                style_.itemHeight};
    }

    float x = style_.margin.left;
    for (int i = 0; i < index; ++i) {
        x += itemWidth(i) + style_.spacing;
    }
    return {x + style_.trackPadding,
            style_.margin.top + style_.trackPadding,
            itemWidth(index),
            style_.itemHeight};
}

int Navigation::itemAt(Point position) const {
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        if (itemRect(i).contains(position)) {
            return i;
        }
    }
    return -1;
}

void Navigation::updatePreferredSize() {
    if (orientation_ == NavigationOrientation::Vertical) {
        const float height = style_.margin.top + style_.margin.bottom +
                             static_cast<float>(items_.size()) * style_.itemHeight +
                             static_cast<float>(items_.empty() ? 0 : items_.size() - 1) *
                                 style_.spacing;
        setPreferredSize({collapsed_ ? style_.collapsedWidth : style_.minWidth, height});
    } else {
        float width = style_.margin.left + style_.margin.right +
                      style_.trackPadding * 2.0f;
        for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
            width += itemWidth(i);
            if (i + 1 < static_cast<int>(items_.size())) {
                width += style_.spacing;
            }
        }
        setPreferredSize(
            {width, style_.margin.top + style_.margin.bottom + style_.itemHeight +
                        style_.trackPadding * 2.0f});
    }
}

void Navigation::refreshIndicator(bool animate) {
    if (items_.empty() || selected_ < 0) {
        indicatorValid_ = false;
        return;
    }
    const Rect target = itemRect(selected_);
    if (target.width <= 0.0f || target.height <= 0.0f) {
        indicatorValid_ = false;
        return;
    }

    if (!indicatorValid_ || !animate || !animationsEnabled()) {
        indicator_ = target;
        indicatorValid_ = true;
        indicatorAnimation_.stop();
        return;
    }

    animationFrom_ = indicator_;
    animationTo_ = target;
    if (animationFrom_.x == animationTo_.x && animationFrom_.y == animationTo_.y &&
        animationFrom_.width == animationTo_.width &&
        animationFrom_.height == animationTo_.height) {
        indicator_ = target;
        return;
    }

    const float distance =
        std::hypot(animationTo_.x - animationFrom_.x,
                   animationTo_.y - animationFrom_.y);
    // WinUI-like adaptive timing: nearby items feel snappy, long jumps get a
    // little more time instead of moving at an extreme velocity.
    const float duration =
        0.18f + std::min(0.22f, distance / 800.0f);
    indicatorAnimation_.start(0.0f, 1.0f, duration, Easing::EaseOutBackSoft);
    if (indicatorAnimation_.running()) {
        requestAnimation();
    } else {
        indicator_ = target;
    }
}

void Navigation::onPaint(Painter& painter) {
    const float itemRadius =
        Theme::controlRadius(style_.cornerRadius, width(), style_.itemHeight);
    if (style_.background.visible()) {
        painter.fillRoundRect({0.0f, 0.0f, width(), height()},
                              itemRadius,
                              style_.background);
    }
    if (orientation_ == NavigationOrientation::Horizontal &&
        (style_.trackBackground.visible() || style_.trackBorder.visible())) {
        float contentWidth = style_.margin.left + style_.margin.right +
                             style_.trackPadding * 2.0f;
        for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
            contentWidth += itemWidth(i);
            if (i + 1 < static_cast<int>(items_.size())) {
                contentWidth += style_.spacing;
            }
        }
        const Rect track{style_.margin.left,
                         style_.margin.top,
                         std::max(0.0f,
                                  std::min(contentWidth, width()) - style_.margin.left),
                         style_.itemHeight + style_.trackPadding * 2.0f};
        if (!track.empty()) {
            const float radius =
                std::max(0.0f, std::min(style_.trackCornerRadius,
                                        std::min(track.width, track.height) * 0.5f));
            if (style_.trackBackground.visible()) {
                painter.fillRoundRect(track, radius, style_.trackBackground);
            }
            if (style_.trackBorder.visible() && style_.trackBorderWidth > 0.0f) {
                const float inset = style_.trackBorderWidth * 0.5f;
                painter.strokeRoundRect({track.x + inset, track.y + inset,
                                         std::max(0.0f, track.width - inset * 2.0f),
                                         std::max(0.0f, track.height - inset * 2.0f)},
                                        std::max(0.0f, radius - inset),
                                        style_.trackBorder,
                                        style_.trackBorderWidth);
            }
        }
    }

    if (!indicatorValid_) {
        refreshIndicator(false);
    }

    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const Rect rect = itemRect(i);
        if (i == hovered_ && i != selected_) {
            painter.fillRoundRect(rect, itemRadius, style_.itemHover);
        }
    }

    if (indicatorValid_) {
        painter.fillRoundRect(indicator_, itemRadius, style_.indicator);
    }

    const bool iconOnly =
        collapsed_ && orientation_ == NavigationOrientation::Vertical;

    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const Rect rect = itemRect(i);
        const NavigationItem& item = items_[static_cast<std::size_t>(i)];
        const Color itemColor = i == selected_ ? style_.selectedText : style_.text;
        const bool hasIcon = !item.icon.empty();
        if (iconOnly) {
            continue;
        }

        const float textLeft =
            hasIcon ? rect.x + style_.itemPadding + style_.iconSize + style_.iconGap
                    : rect.x;
        TextStyle text;
        text.font = style_.font;
        text.color = itemColor;
        text.align = hasIcon ? TextAlign::Left : style_.textAlign;
        text.valign = TextVAlign::Middle;
        const float widthForText =
            hasIcon ? std::max(0.0f, rect.right() - style_.itemPadding - textLeft)
                    : rect.width;
        painter.drawText(item.text,
                         Rect{textLeft, rect.y, widthForText, rect.height},
                         text);
    }

    // Icons are a separate pass so they cannot be covered by an adjacent item's
    // text or hover fill, and so collapsed rails keep all glyphs visible.
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const NavigationItem& item = items_[static_cast<std::size_t>(i)];
        if (item.icon.empty()) {
            continue;
        }
        const Rect rect = itemRect(i);
        TextStyle icon;
        icon.font = style_.iconFont;
        icon.font.size = style_.iconSize;
        icon.color = i == selected_ ? style_.selectedText : style_.text;
        icon.align = TextAlign::Center;
        icon.valign = TextVAlign::Middle;

        Rect iconRect;
        if (iconOnly) {
            iconRect = rect;
        } else {
            iconRect = {rect.x + style_.itemPadding,
                        rect.y + (rect.height - style_.iconSize) * 0.5f,
                        style_.iconSize,
                        style_.iconSize};
        }
        painter.drawText(item.icon, iconRect, icon);
    }

    const float focusAmount = focusAnimation_.value();
    if (keyboardFocus_ && hasFocus() && showFocusRing() &&
        indicatorValid_ && focusAmount > 0.001f) {
        const Rect rect = indicator_;
        painter.strokeRoundRect({rect.x + 1.0f, rect.y + 1.0f,
                                 std::max(0.0f, rect.width - 2.0f),
                                 std::max(0.0f, rect.height - 2.0f)},
                                std::max(0.0f, style_.cornerRadius - 1.0f),
                                Color::white().withAlpha(0.35f * focusAmount),
                                1.0f);
    }
}

bool Navigation::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    setFocus();
    keyboardFocus_ = false;
    focusAnimation_.snapTo(0.0f);
    const int index = itemAt(event.position);
    if (index >= 0) {
        setSelectedIndex(index);
    }
    return true;
}

bool Navigation::onMouseMove(MouseEvent& event) {
    const int index = itemAt(event.position);
    if (index != hovered_) {
        hovered_ = index;
        invalidate();
    }
    return false;
}

void Navigation::onMouseLeave() {
    if (hovered_ == -1) {
        return;
    }
    hovered_ = -1;
    invalidate();
}

bool Navigation::onKeyDown(KeyEvent& event) {
    if (!enabled() || items_.empty()) {
        return false;
    }
    keyboardFocus_ = true;
    focusAnimation_.start(1.0f, 0.12f, Easing::EaseOutCubic);
    if (focusAnimation_.running()) {
        requestAnimation();
    }

    int next = selected_;
    if (event.key == Key::Home) {
        next = 0;
    } else if (event.key == Key::End) {
        next = static_cast<int>(items_.size()) - 1;
    } else if (orientation_ == NavigationOrientation::Vertical) {
        if (event.key == Key::Up) {
            --next;
        } else if (event.key == Key::Down) {
            ++next;
        } else {
            return false;
        }
    } else {
        if (event.key == Key::Left) {
            --next;
        } else if (event.key == Key::Right) {
            ++next;
        } else {
            return false;
        }
    }
    next = std::clamp(next, 0, static_cast<int>(items_.size()) - 1);
    setSelectedIndex(next);
    return true;
}

bool Navigation::onAnimationFrame(float deltaSeconds) {
    bool active = false;
    if (indicatorAnimation_.running()) {
        indicatorAnimation_.tick(deltaSeconds);
        indicator_ = lerpRect(animationFrom_, animationTo_, indicatorAnimation_.value());
        if (!indicatorAnimation_.running()) {
            indicator_ = animationTo_;
        }
        active = true;
    }
    if (focusAnimation_.running()) {
        focusAnimation_.tick(deltaSeconds);
        active = true;
    }
    if (active) {
        invalidate();
    }
    return active;
}

void Navigation::onResize(Size size) {
    (void)size;
    indicatorValid_ = false;
    refreshIndicator(false);
}

void Navigation::onFocusIn() {
    keyboardFocus_ = true;
    focusAnimation_.start(1.0f, 0.12f, Easing::EaseOutCubic);
    if (focusAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
}

void Navigation::onFocusOut() {
    focusAnimation_.start(0.0f, 0.1f, Easing::EaseOutCubic);
    if (focusAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
}

}  // namespace crui
