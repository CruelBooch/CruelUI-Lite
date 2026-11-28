#include "crui/widgets/scroll_view.h"

#include <algorithm>
#include <cmath>

#include "crui/painter.h"
#include "crui/theme.h"

namespace crui {

class ScrollViewBar final : public Widget {
public:
    explicit ScrollViewBar(ScrollView& owner) : owner_(&owner) {}

    void onPaint(Painter& painter) override {
        const Rect thumb = thumbRect();
        const float radius = std::max(0.0f, std::min(Theme::smallRadius(4.0f),
                                                     std::min(width(), height()) * 0.5f));
        painter.fillRoundRect({0.0f, 0.0f, width(), height()},
                              radius,
                              Color::hex(0x142033, 0.75f));
        painter.fillRoundRect(thumb, radius, Color::hex(0x4F6384, 0.95f));
    }

    bool onMouseDown(MouseEvent& event) override {
        if (event.button != MouseButton::Left) {
            return false;
        }
        const Rect thumb = thumbRect();
        if (thumb.contains(event.position)) {
            dragging_ = true;
            dragOffset_ = event.position.y - thumb.y;
            return true;
        }
        const float direction = event.position.y < thumb.y ? -1.0f : 1.0f;
        owner_->setScrollY(owner_->scrollY() + direction * owner_->height() * 0.8f);
        return true;
    }

    bool onMouseMove(MouseEvent& event) override {
        if (!dragging_) {
            return false;
        }
        const float thumbHeight = thumbRect().height;
        const float travel = std::max(1.0f, height() - thumbHeight);
        const float y = std::clamp(event.position.y - dragOffset_, 0.0f, travel);
        const float maxScroll = owner_->maxScrollY();
        owner_->setScrollY(maxScroll * (y / travel));
        return true;
    }

    bool onMouseUp(MouseEvent& event) override {
        (void)event;
        dragging_ = false;
        return true;
    }

    void onCaptureLost() override {
        dragging_ = false;
    }

private:
    Rect thumbRect() const {
        const float viewport = std::max(1.0f, height());
        const float content = owner_->contentHeight();
        const float thumbHeight = std::clamp(viewport * viewport / std::max(viewport, content),
                                             24.0f,
                                             viewport);
        const float maxScroll = owner_->maxScrollY();
        const float travel = std::max(0.0f, viewport - thumbHeight);
        const float y = maxScroll > 0.0f
                            ? travel * (owner_->scrollY() / maxScroll)
                            : 0.0f;
        return {0.0f, y, width(), thumbHeight};
    }

    ScrollView* owner_ = nullptr;
    bool dragging_ = false;
    float dragOffset_ = 0.0f;
};

ScrollView::ScrollView() {
    setPreferredSize({320.0f, 240.0f});
    bar_ = addChild<ScrollViewBar>(*this);
    bar_->setVisible(false);
}

ScrollView::~ScrollView() = default;

void ScrollView::setContent(std::unique_ptr<Widget> content) {
    if (content_ != nullptr) {
        removeChild(content_);
        content_ = nullptr;
    }
    if (!content) {
        updateLayout();
        return;
    }
    content_ = addChild(std::move(content));
    if (bar_ != nullptr) {
        bar_->raise();
    }
    updateLayout();
}

void ScrollView::setScrollY(float y) {
    scrollAnimation_.stop();
    scrollTarget_ = std::clamp(y, 0.0f, maxScrollY());
    applyScroll(scrollTarget_);
}

void ScrollView::applyScroll(float y) {
    const float clamped = std::clamp(y, 0.0f, maxScrollY());
    if (clamped == scrollY_) {
        return;
    }
    scrollY_ = clamped;
    updateLayout();
    invalidate();
}

void ScrollView::animateTo(float y) {
    scrollTarget_ = std::clamp(y, 0.0f, maxScrollY());
    if (scrollTarget_ == scrollY_) {
        return;
    }
    scrollAnimation_.start(scrollY_, scrollTarget_, 0.18f, Easing::EaseOutCubic);
    if (scrollAnimation_.running()) {
        requestAnimation();
    } else {
        applyScroll(scrollTarget_);
    }
}

float ScrollView::contentHeight() const {
    if (contentHeightOverride_ > 0.0f) {
        return contentHeightOverride_;
    }
    if (content_ == nullptr) {
        return 0.0f;
    }
    return std::max(content_->sizeHint().height, content_->height());
}

void ScrollView::setContentHeight(float height) {
    contentHeightOverride_ = std::max(0.0f, height);
    updateLayout();
}

void ScrollView::refresh() {
    updateLayout();
}

bool ScrollView::scrollbarVisible() const {
    return contentHeight() > height() + 0.5f;
}

float ScrollView::maxScrollY() const {
    return std::max(0.0f, contentHeight() - height());
}

void ScrollView::updateLayout() {
    if (content_ == nullptr) {
        if (bar_ != nullptr) {
            bar_->setVisible(false);
        }
        return;
    }

    const float viewportHeight = std::max(1.0f, height());
    const float contentH = contentHeight();
    const bool needBar = contentH > viewportHeight + 0.5f;
    const float contentWidth = std::max(1.0f, width() - (needBar ? 12.0f : 0.0f));

    scrollY_ = std::clamp(scrollY_, 0.0f, std::max(0.0f, contentH - viewportHeight));
    scrollTarget_ = std::clamp(scrollTarget_, 0.0f, std::max(0.0f, contentH - viewportHeight));
    content_->setBounds(0.0f,
                        -scrollY_,
                        contentWidth,
                        std::max(contentH, viewportHeight));

    if (bar_ != nullptr) {
        bar_->setVisible(needBar);
        if (needBar) {
            bar_->setBounds(width() - 8.0f, 0.0f, 8.0f, viewportHeight);
            bar_->raise();
        }
    }
}

bool ScrollView::onWheel(WheelEvent& event) {
    if (!scrollbarVisible()) {
        return false;
    }
    animateTo(scrollTarget_ - event.delta * 72.0f);
    return true;
}

bool ScrollView::onAnimationFrame(float deltaSeconds) {
    if (!scrollAnimation_.running()) {
        return false;
    }
    scrollAnimation_.tick(deltaSeconds);
    applyScroll(scrollAnimation_.value());
    return scrollAnimation_.running();
}

bool ScrollView::onKeyDown(KeyEvent& event) {
    if (!scrollbarVisible()) {
        return false;
    }
    const float page = std::max(24.0f, height() * 0.8f);
    switch (event.key) {
        case Key::PageUp:
            animateTo(scrollTarget_ - page);
            return true;
        case Key::PageDown:
            animateTo(scrollTarget_ + page);
            return true;
        case Key::Home:
            animateTo(0.0f);
            return true;
        case Key::End:
            animateTo(maxScrollY());
            return true;
        default:
            return false;
    }
}

void ScrollView::onResize(Size size) {
    (void)size;
    updateLayout();
}

void ScrollView::onChildGeometryChanged(Widget& child) {
    if (&child == content_) {
        updateLayout();
    }
}

}  // namespace crui
