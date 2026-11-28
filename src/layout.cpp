#include "crui/layout.h"

#include <algorithm>

#include "crui/widget.h"

namespace crui {

StackLayout::StackLayout(Direction direction, float spacing, Insets margin)
    : direction_(direction), spacing_(std::max(0.0f, spacing)), margin_(margin) {}

void StackLayout::add(Widget& widget, float stretch) {
    const auto it = std::find_if(items_.begin(),
                                 items_.end(),
                                 [&widget](const Item& item) { return item.widget == &widget; });
    if (it != items_.end()) {
        it->stretch = std::max(0.0f, stretch);
        if (host_ != nullptr) {
            host_->relayout();
        }
        return;
    }
    items_.push_back(Item{&widget, std::max(0.0f, stretch)});
    if (host_ != nullptr) {
        host_->relayout();
    }
}

void StackLayout::remove(Widget& widget) {
    const auto oldSize = items_.size();
    items_.erase(std::remove_if(items_.begin(),
                                items_.end(),
                                [&widget](const Item& item) { return item.widget == &widget; }),
                 items_.end());
    if (items_.size() != oldSize && host_ != nullptr) {
        host_->relayout();
    }
}

void StackLayout::clear() {
    if (items_.empty()) {
        return;
    }
    items_.clear();
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void StackLayout::setDirection(Direction direction) {
    if (direction_ == direction) {
        return;
    }
    direction_ = direction;
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void StackLayout::setSpacing(float spacing) {
    spacing_ = std::max(0.0f, spacing);
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void StackLayout::setMargin(Insets margin) {
    margin_ = margin;
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void StackLayout::setCrossAlign(CrossAlign align) {
    if (crossAlign_ == align) {
        return;
    }
    crossAlign_ = align;
    if (host_ != nullptr) {
        host_->relayout();
    }
}

Size StackLayout::measure(const Widget& parent) const {
    const bool vertical = direction_ == Direction::Vertical;
    float main = 0.0f;
    float cross = 0.0f;
    int count = 0;
    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible()) {
            continue;
        }
        const Size hint = item.widget->sizeHint();
        if (vertical) {
            main += hint.height;
            cross = std::max(cross, hint.width);
        } else {
            main += hint.width;
            cross = std::max(cross, hint.height);
        }
        ++count;
    }
    if (count == 0) {
        return {margin_.horizontal(), margin_.vertical()};
    }
    const float spacing = spacing_ * static_cast<float>(count - 1);
    return vertical ? Size{cross + margin_.horizontal(), main + spacing + margin_.vertical()}
                    : Size{main + spacing + margin_.horizontal(), cross + margin_.vertical()};
}

void StackLayout::onChildRemoved(Widget& child) {
    remove(child);
}

void StackLayout::apply(Widget& parent, const Rect& content) {
    host_ = &parent;
    const Rect inner = content.inset(margin_);
    const bool vertical = direction_ == Direction::Vertical;
    const float availableMain = vertical ? inner.height : inner.width;

    std::vector<const Item*> visible;
    visible.reserve(items_.size());
    for (const Item& item : items_) {
        if (item.widget != nullptr && item.widget->parent() == &parent && item.widget->visible()) {
            visible.push_back(&item);
        }
    }

    if (visible.empty()) {
        return;
    }

    float fixedMain = 0.0f;
    float totalStretch = 0.0f;
    for (const Item* item : visible) {
        if (item->stretch > 0.0f) {
            totalStretch += item->stretch;
        } else {
            const Size hint = item->widget->sizeHint();
            fixedMain += vertical ? hint.height : hint.width;
        }
    }

    const float totalSpacing = spacing_ * static_cast<float>(visible.size() - 1);
    const float flexibleMain = std::max(0.0f, availableMain - fixedMain - totalSpacing);

    float cursor = vertical ? inner.y : inner.x;
    for (const Item* item : visible) {
        float extent = 0.0f;
        if (item->stretch > 0.0f) {
            extent = totalStretch > 0.0f ? flexibleMain * item->stretch / totalStretch : 0.0f;
        } else {
            const Size hint = item->widget->sizeHint();
            extent = vertical ? hint.height : hint.width;
        }

        if (vertical) {
            float width = inner.width;
            float x = inner.x;
            if (crossAlign_ != CrossAlign::Stretch) {
                const Size hint = item->widget->sizeHint();
                width = std::min(inner.width, hint.width);
                const float free = inner.width - width;
                if (crossAlign_ == CrossAlign::Center) {
                    x += free * 0.5f;
                } else if (crossAlign_ == CrossAlign::End) {
                    x += free;
                }
            }
            item->widget->setBounds(x, cursor, width, extent);
        } else {
            float height = inner.height;
            float y = inner.y;
            if (crossAlign_ != CrossAlign::Stretch) {
                const Size hint = item->widget->sizeHint();
                height = std::min(inner.height, hint.height);
                const float free = inner.height - height;
                if (crossAlign_ == CrossAlign::Center) {
                    y += free * 0.5f;
                } else if (crossAlign_ == CrossAlign::End) {
                    y += free;
                }
            }
            item->widget->setBounds(cursor, y, extent, height);
        }
        cursor += extent + spacing_;
    }
}


FlowLayout::FlowLayout(float spacing, Insets margin)
    : spacing_(std::max(0.0f, spacing)), margin_(margin) {}

void FlowLayout::add(Widget& widget) {
    if (std::find(items_.begin(), items_.end(), &widget) != items_.end()) {
        return;
    }
    items_.push_back(&widget);
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void FlowLayout::remove(Widget& widget) {
    items_.erase(std::remove(items_.begin(), items_.end(), &widget), items_.end());
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void FlowLayout::clear() {
    if (items_.empty()) {
        return;
    }
    items_.clear();
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void FlowLayout::setSpacing(float spacing) {
    spacing_ = std::max(0.0f, spacing);
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void FlowLayout::setMargin(Insets margin) {
    margin_ = margin;
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void FlowLayout::onChildRemoved(Widget& child) {
    remove(child);
}

void FlowLayout::apply(Widget& parent, const Rect& content) {
    host_ = &parent;
    const Rect inner = content.inset(margin_);
    float x = inner.x;
    float y = inner.y;
    float lineHeight = 0.0f;
    bool hasItem = false;
    for (Widget* widget : items_) {
        if (widget == nullptr || widget->parent() != &parent || !widget->visible()) {
            continue;
        }
        const Size hint = widget->sizeHint();
        if (hasItem && x + hint.width > inner.right() + 0.5f) {
            x = inner.x;
            y += lineHeight + spacing_;
            lineHeight = 0.0f;
        }
        widget->setBounds(x, y, hint.width, hint.height);
        x += hint.width + spacing_;
        lineHeight = std::max(lineHeight, hint.height);
        hasItem = true;
    }
}

Size FlowLayout::measure(const Widget& parent) const {
    const float available =
        std::max(1.0f, parent.width() - margin_.horizontal());
    float x = 0.0f;
    float y = 0.0f;
    float lineHeight = 0.0f;
    float widest = 0.0f;
    bool hasItem = false;
    for (Widget* widget : items_) {
        if (widget == nullptr || widget->parent() != &parent || !widget->visible()) {
            continue;
        }
        const Size hint = widget->sizeHint();
        if (hasItem && x + hint.width > available + 0.5f) {
            x = 0.0f;
            y += lineHeight + spacing_;
            lineHeight = 0.0f;
        }
        widest = std::max(widest, x + hint.width);
        x += hint.width + spacing_;
        lineHeight = std::max(lineHeight, hint.height);
        hasItem = true;
    }
    return {widest + margin_.horizontal(),
            y + lineHeight + margin_.vertical()};
}

}  // namespace crui
