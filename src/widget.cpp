#include "crui/widget.h"

#include <algorithm>
#include <cassert>

#include "crui/layout.h"
#include "crui/painter.h"
#include "crui/window.h"

namespace crui {

namespace {
bool g_focusRingsEnabled = true;
}

bool focusRingsEnabled() {
    return g_focusRingsEnabled;
}

void setFocusRingsEnabled(bool enabled) {
    g_focusRingsEnabled = enabled;
}

Widget::Widget() = default;
Widget::~Widget() = default;

Widget* Widget::addChild(std::unique_ptr<Widget> child) {
    if (!child) {
        return nullptr;
    }
    assert(child->parent_ == nullptr && "widget already has a parent");
    if (child->parent_ != nullptr) {
        return nullptr;
    }

    Widget* raw = child.get();
    child->parent_ = this;
    child->setWindowRecursive(window_);
    children_.push_back(std::move(child));
    invalidate();
    return raw;
}

void Widget::removeChild(Widget* child) {
    if (!child) {
        return;
    }
    const auto it = std::find_if(children_.begin(),
                                 children_.end(),
                                 [child](const std::unique_ptr<Widget>& item) {
                                     return item.get() == child;
                                 });
    if (it == children_.end()) {
        return;
    }

    if (window_) {
        window_->notifyWidgetRemoved(child);
    }
    if (layout_) {
        layout_->onChildRemoved(*child);
    }
    child->parent_ = nullptr;
    child->setWindowRecursive(nullptr);
    children_.erase(it);
    relayout();
    invalidate();
}

void Widget::clearChildren() {
    while (!children_.empty()) {
        removeChild(children_.back().get());
    }
}

void Widget::setBounds(const Rect& bounds) {
    const Rect normalized{bounds.x,
                          bounds.y,
                          std::max(0.0f, bounds.width),
                          std::max(0.0f, bounds.height)};
    if (normalized == bounds_) {
        return;
    }
    bounds_ = normalized;
    invalidateSizeHint();
    onResize(bounds_.size());
    relayout();
    invalidate();
}

Size Widget::sizeHint() const {
    Size hint = preferredSize_;
    if (layout_ != nullptr && (autoWidth_ || autoHeight_)) {
        if (!sizeHintCacheValid_) {
            sizeHintCache_ = layout_->measure(*this);
            sizeHintCacheValid_ = true;
        }
        const Size& measured = sizeHintCache_;
        if (autoWidth_) {
            hint.width = measured.width;
        }
        if (autoHeight_) {
            hint.height = measured.height;
        }
    }
    hint.width = std::clamp(hint.width, minSize_.width, maxSize_.width);
    hint.height = std::clamp(hint.height, minSize_.height, maxSize_.height);
    return hint;
}

void Widget::setPreferredSize(Size size) {
    preferredSize_ = {std::max(0.0f, size.width), std::max(0.0f, size.height)};
    updateGeometry();
}

void Widget::setAutoSize(bool width, bool height) {
    if (autoWidth_ == width && autoHeight_ == height) {
        return;
    }
    autoWidth_ = width;
    autoHeight_ = height;
    updateGeometry();
}

void Widget::setAutoWidth(bool enabled) {
    setAutoSize(enabled, autoHeight_);
}

void Widget::setAutoHeight(bool enabled) {
    setAutoSize(autoWidth_, enabled);
}

void Widget::setMinSize(Size size) {
    minSize_ = {std::clamp(std::max(0.0f, size.width), 0.0f, maxSize_.width),
                std::clamp(std::max(0.0f, size.height), 0.0f, maxSize_.height)};
    updateGeometry();
}

void Widget::setMaxSize(Size size) {
    maxSize_ = {std::max(minSize_.width, std::max(0.0f, size.width)),
                std::max(minSize_.height, std::max(0.0f, size.height))};
    updateGeometry();
}

void Widget::setVisible(bool visible) {
    if (visible_ == visible) {
        return;
    }
    visible_ = visible;
    if (window_) {
        window_->notifyWidgetStateChanged(this);
    }
    updateGeometry();
    invalidate();
}

void Widget::setHitTestEnabled(bool enabled) {
    hitTestEnabled_ = enabled;
}

void Widget::setEnabled(bool enabled) {
    if (enabled_ == enabled) {
        return;
    }
    enabled_ = enabled;
    if (window_) {
        window_->notifyWidgetStateChanged(this);
    }
    invalidate();
}

void Widget::setFocusPolicy(FocusPolicy policy) {
    if (focusPolicy_ == policy) {
        return;
    }
    focusPolicy_ = policy;
    if (policy == FocusPolicy::None && focused_ && window_ != nullptr) {
        window_->setFocusWidget(nullptr);
    }
}

void Widget::setFocus() {
    if (!window_ || !enabled_ || !visible_ || !focusable_) {
        return;
    }
    window_->setFocusWidget(this);
}

void Widget::setFocusable(bool focusable) {
    if (focusable_ == focusable) {
        return;
    }
    focusable_ = focusable;
    if (!focusable_ && focused_ && window_ != nullptr) {
        window_->setFocusWidget(nullptr);
    }
}

void Widget::setShowFocusRing(bool visible) {
    if (showFocusRing_ == visible) {
        return;
    }
    showFocusRing_ = visible;
    invalidate();
}

void Widget::setClipToBounds(bool clip) {
    if (clipToBounds_ == clip) {
        return;
    }
    clipToBounds_ = clip;
    invalidate();
}

void Widget::raise() {
    if (parent_ == nullptr) {
        return;
    }
    auto& siblings = parent_->children_;
    const auto it = std::find_if(
        siblings.begin(), siblings.end(), [this](const std::unique_ptr<Widget>& child) {
            return child.get() == this;
        });
    if (it == siblings.end() || it + 1 == siblings.end()) {
        return;
    }
    std::unique_ptr<Widget> child = std::move(*it);
    siblings.erase(it);
    siblings.push_back(std::move(child));
    parent_->invalidate();
}

void Widget::lower() {
    if (parent_ == nullptr) {
        return;
    }
    auto& siblings = parent_->children_;
    const auto it = std::find_if(
        siblings.begin(), siblings.end(), [this](const std::unique_ptr<Widget>& child) {
            return child.get() == this;
        });
    if (it == siblings.end() || it == siblings.begin()) {
        return;
    }
    std::unique_ptr<Widget> child = std::move(*it);
    siblings.erase(it);
    siblings.insert(siblings.begin(), std::move(child));
    parent_->invalidate();
}

void Widget::setLayout(std::unique_ptr<Layout> layout) {
    layout_ = std::move(layout);
    invalidateSizeHint();
    relayout();
    invalidate();
}

void Widget::relayout() {
    if (layoutSuspended_) {
        layoutPending_ = true;
        return;
    }
    layoutPending_ = false;
    if (layout_) {
        layout_->apply(*this, contentRect());
    }
}

void Widget::setLayoutSuspended(bool suspended) {
    if (layoutSuspended_ == suspended) {
        return;
    }
    layoutSuspended_ = suspended;
    if (!layoutSuspended_) {
        resumeLayout();
    }
}

void Widget::resumeLayout() {
    if (layoutSuspended_) {
        layoutSuspended_ = false;
    }
    if (layoutPending_ || layout_) {
        relayout();
    }
}

void Widget::invalidateSizeHint() {
    for (Widget* widget = this; widget != nullptr; widget = widget->parent_) {
        widget->sizeHintCacheValid_ = false;
    }
}

void Widget::updateGeometry() {
    invalidateSizeHint();
    if (parent_) {
        parent_->onChildGeometryChanged(*this);
        if (window_ != nullptr && window_->deferredLayout()) {
            window_->requestLayout();
        } else {
            parent_->relayout();
        }
        invalidate();
    } else if (window_ != nullptr && window_->deferredLayout()) {
        window_->requestLayout();
    } else {
        relayout();
        invalidate();
    }
}

void Widget::invalidate() {
    if (window_) {
        window_->invalidate();
    }
}

void Widget::invalidate(const Rect& rect) {
    if (window_ == nullptr) {
        return;
    }
    const Point origin = mapToWindow({rect.x, rect.y});
    window_->invalidate({origin.x, origin.y, rect.width, rect.height});
}

void Widget::requestAnimation() {
    if (window_ != nullptr) {
        window_->requestAnimation();
    }
}

bool Widget::onAnimationFrame(float deltaSeconds) {
    (void)deltaSeconds;
    return false;
}

bool Widget::tickAnimations(float deltaSeconds) {
    bool active = onAnimationFrame(deltaSeconds);
    for (const auto& child : children_) {
        active = child->tickAnimations(deltaSeconds) || active;
    }
    return active;
}

Point Widget::mapToWindow(Point point) const {
    Point result = point;
    for (const Widget* current = this; current != nullptr; current = current->parent_) {
        result.x += current->bounds_.x;
        result.y += current->bounds_.y;
    }
    return result;
}

Point Widget::mapFromWindow(Point point) const {
    Point result = point;
    for (const Widget* current = this; current != nullptr; current = current->parent_) {
        result.x -= current->bounds_.x;
        result.y -= current->bounds_.y;
    }
    return result;
}

void Widget::setWindowRecursive(Window* window) {
    window_ = window;
    for (const auto& child : children_) {
        child->setWindowRecursive(window);
    }
}

Widget* Widget::hitTest(Point localPoint) {
    if (!visible_ || !hitTestEnabled_ ||
        !Rect{0.0f, 0.0f, bounds_.width, bounds_.height}.contains(localPoint)) {
        return nullptr;
    }

    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        Widget* child = it->get();
        const Point childPoint{localPoint.x - child->bounds_.x, localPoint.y - child->bounds_.y};
        if (Widget* hit = child->hitTest(childPoint)) {
            return hit;
        }
    }
    return this;
}

void Widget::paintTree(Painter& painter) {
    if (!visible_ || (bounds_.empty() && clipToBounds_)) {
        return;
    }

    onPaint(painter);

    for (const auto& child : children_) {
        if (!child->visible_ || (child->bounds_.empty() && child->clipToBounds_)) {
            continue;
        }

        painter.save();
        painter.translate(child->bounds_.x, child->bounds_.y);
        const bool visible =
            !child->clipToBounds_ ||
            painter.clipRect(
                Rect{0.0f, 0.0f, child->bounds_.width, child->bounds_.height});
        if (visible) {
            child->paintTree(painter);
        }
        painter.restore();
    }
}

void Widget::onPaint(Painter& painter) {
    (void)painter;
}

bool Widget::onMouseDown(MouseEvent& event) {
    (void)event;
    return false;
}

bool Widget::onMouseUp(MouseEvent& event) {
    (void)event;
    return false;
}

bool Widget::onMouseMove(MouseEvent& event) {
    (void)event;
    return false;
}

void Widget::onMouseEnter() {}

void Widget::onMouseLeave() {}

bool Widget::onWheel(WheelEvent& event) {
    (void)event;
    return false;
}

bool Widget::onKeyDown(KeyEvent& event) {
    (void)event;
    return false;
}

bool Widget::onKeyUp(KeyEvent& event) {
    (void)event;
    return false;
}

bool Widget::onTextInput(char32_t character) {
    (void)character;
    return false;
}

void Widget::onImeComposition(std::string_view text) {
    (void)text;
}

void Widget::onImeEndComposition() {}

Rect Widget::imeCaretRect() {
    return {};
}

void Widget::notifyImePositionChanged() {
    if (window_ != nullptr) {
        window_->updateImePosition();
    }
}

void Widget::onFocusIn() {}

void Widget::onFocusOut() {}

void Widget::onPointerPressOutside() {}

void Widget::onResize(Size size) {
    (void)size;
}

void Widget::onChildGeometryChanged(Widget& child) {
    (void)child;
}

void Widget::onCaptureLost() {}

}  // namespace crui
