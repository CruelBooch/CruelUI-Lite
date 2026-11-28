#pragma once

#include <memory>
#include <utility>

#include "crui/animation.h"
#include "crui/widget.h"

namespace crui {

class ScrollViewBar;

// Vertical scroll container. The content is a normal child widget whose height
// may exceed the viewport; its layout still runs against the full content height.
class ScrollView final : public Widget {
public:
    ScrollView();
    ~ScrollView() override;

    void setContent(std::unique_ptr<Widget> content);
    template <typename T, typename... Args>
    T* setContent(Args&&... args) {
        auto content = std::make_unique<T>(std::forward<Args>(args)...);
        T* raw = content.get();
        setContent(std::move(content));
        return raw;
    }

    Widget* content() const { return content_; }

    float scrollY() const { return scrollY_; }
    void setScrollY(float y);
    void scrollTo(float y) { setScrollY(y); }

    float contentHeight() const;
    void setContentHeight(float height);
    void refresh();
    bool scrollbarVisible() const;

    bool onWheel(WheelEvent& event) override;
    bool onKeyDown(KeyEvent& event) override;
    bool onAnimationFrame(float deltaSeconds) override;
    void onResize(Size size) override;
    void onChildGeometryChanged(Widget& child) override;

private:
    friend class ScrollViewBar;

    void updateLayout();
    void applyScroll(float y);
    void animateTo(float y);
    float maxScrollY() const;

    Widget* content_ = nullptr;
    ScrollViewBar* bar_ = nullptr;
    float scrollY_ = 0.0f;
    float scrollTarget_ = 0.0f;
    float contentHeightOverride_ = 0.0f;
    Animation scrollAnimation_;
};

}  // namespace crui
