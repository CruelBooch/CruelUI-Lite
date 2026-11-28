#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "crui/event.h"
#include "crui/geometry.h"

namespace crui {

class Layout;
class Painter;
class Window;

// Process-wide focus-ring switch. This only affects focus-ring decoration;
// focus borders and keyboard focus itself are unchanged.
bool focusRingsEnabled();
void setFocusRingsEnabled(bool enabled);

// Base of the retained-mode tree. A widget owns its children and stores its
// visual state; there is no separate virtual DOM or command list.
class Widget {
public:
    Widget();
    virtual ~Widget();

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;
    Widget(Widget&&) = delete;
    Widget& operator=(Widget&&) = delete;

    Widget* parent() const { return parent_; }
    Window* window() const { return window_; }
    const std::vector<std::unique_ptr<Widget>>& children() const { return children_; }

    Widget* addChild(std::unique_ptr<Widget> child);

    template <typename T, typename... Args>
    T* addChild(Args&&... args) {
        static_assert(std::is_base_of_v<Widget, T>, "addChild<T> requires a Widget type");
        auto child = std::make_unique<T>(std::forward<Args>(args)...);
        T* raw = child.get();
        addChild(std::move(child));
        return raw;
    }

    void removeChild(Widget* child);
    void clearChildren();

    const Rect& bounds() const { return bounds_; }
    void setBounds(const Rect& bounds);
    void setBounds(float x, float y, float width, float height) {
        setBounds(Rect{x, y, width, height});
    }

    // QWidget-style aliases. geometry() is the same rectangle as bounds().
    const Rect& geometry() const { return bounds_; }
    void setGeometry(const Rect& geometry) { setBounds(geometry); }
    void setGeometry(float x, float y, float width, float height) {
        setBounds(Rect{x, y, width, height});
    }

    float x() const { return bounds_.x; }
    float y() const { return bounds_.y; }
    float width() const { return bounds_.width; }
    float height() const { return bounds_.height; }
    Size size() const { return bounds_.size(); }

    // Used by StackLayout. A widget may override this or simply set a
    // preferred size. The default is intentionally modest and replaceable.
    virtual Size sizeHint() const;
    void setPreferredSize(Size size);
    const Size& preferredSize() const { return preferredSize_; }

    // Auto sizing derives a container hint from its layout instead of a
    // hard-coded pixel size. Results are clamped by min/max.
    void setAutoSize(bool width = true, bool height = true);
    void setAutoWidth(bool enabled);
    void setAutoHeight(bool enabled);
    bool autoWidth() const { return autoWidth_; }
    bool autoHeight() const { return autoHeight_; }
    void setMinSize(Size size);
    void setMaxSize(Size size);
    Size minSize() const { return minSize_; }
    Size maxSize() const { return maxSize_; }

    bool visible() const { return visible_; }
    void setVisible(bool visible);

    // When false the widget and its subtree are skipped by hit testing, while
    // still painting. Useful for full-window animation overlays that must not
    // steal hover/click from interactive controls underneath.
    bool hitTestEnabled() const { return hitTestEnabled_; }
    void setHitTestEnabled(bool enabled);

    // Non-interactive surfaces may be treated as a window drag handle by
    // frameless windows. Interactive controls keep this false.
    bool dragTransparent() const { return dragTransparent_; }
    void setDragTransparent(bool transparent) { dragTransparent_ = transparent; }
    bool enabled() const { return enabled_; }
    void setEnabled(bool enabled);

    // By default a widget's subtree is clipped to its bounds. Disable this for
    // overlays, badges, shadows, or custom layers that intentionally paint
    // outside their allocated rectangle.
    bool clipToBounds() const { return clipToBounds_; }
    void setClipToBounds(bool clip);
    void raise();
    void lower();

    FocusPolicy focusPolicy() const { return focusPolicy_; }
    void setFocusPolicy(FocusPolicy policy);
    void setFocus();
    bool hasFocus() const { return focused_; }

    // Focus participation is opt-out. A non-focusable widget is skipped by
    // click-focus and Tab traversal even if its FocusPolicy allows them.
    bool focusable() const { return focusable_; }
    void setFocusable(bool focusable);

    // Controls can keep keyboard focus but hide the focus decoration.
    bool showFocusRing() const { return showFocusRing_ && focusRingsEnabled(); }
    void setShowFocusRing(bool visible);

    Cursor cursor() const { return cursor_; }
    void setCursor(Cursor cursor) { cursor_ = cursor; }

    // Allows a widget to vary its cursor by local position, e.g. a text edit
    // showing an arrow over its scrollbars and an I-beam over text.
    virtual Cursor cursorForPosition(Point localPosition) const {
        (void)localPosition;
        return cursor_;
    }

    const std::string& name() const { return name_; }
    void setName(std::string name) { name_ = std::move(name); }

    const std::string& tooltip() const { return tooltip_; }
    void setTooltip(std::string text) { tooltip_ = std::move(text); }

    void setLayout(std::unique_ptr<Layout> layout);

    template <typename T, typename... Args>
    T* setLayout(Args&&... args) {
        static_assert(std::is_base_of_v<Layout, T>, "setLayout<T> requires a Layout type");
        auto layout = std::make_unique<T>(std::forward<Args>(args)...);
        T* raw = layout.get();
        setLayout(std::move(layout));
        return raw;
    }

    Layout* layout() const { return layout_.get(); }
    // Coalesces layouts while building a large subtree. The final resume
    // performs one relayout pass instead of one per child/style change.
    void setLayoutSuspended(bool suspended);
    void resumeLayout();
    bool layoutSuspended() const { return layoutSuspended_; }
    // Invalidates this widget and its ancestors' cached natural size.
    void invalidateSizeHint();
    void relayout();
    void updateGeometry();

    // Area (in this widget's local coordinates) that layouts should occupy.
    // Window overrides this to reserve its custom title bar.
    virtual Rect contentRect() const { return {0.0f, 0.0f, width(), height()}; }

    void invalidate();
    // Invalidates a local rectangle; the host clips the native update region.
    void invalidate(const Rect& rect);
    void update() { invalidate(); }

    // Starts the shared UI frame timer when the widget has something to
    // animate. onAnimationFrame() should return true while it needs more ticks.
    void requestAnimation();
    virtual bool onAnimationFrame(float deltaSeconds);
    bool tickAnimations(float deltaSeconds);

    Point mapToWindow(Point point) const;
    Point mapFromWindow(Point point) const;

    // Returns the deepest visible descendant under a point in this widget's
    // local coordinates. Useful for custom widgets and tests.
    Widget* hitTest(Point localPoint);

    // Framework callbacks. Override only the ones a control needs.
    virtual void onPaint(Painter& painter);
    virtual bool onMouseDown(MouseEvent& event);
    virtual bool onMouseUp(MouseEvent& event);
    virtual bool onMouseMove(MouseEvent& event);
    virtual void onMouseEnter();
    virtual void onMouseLeave();
    virtual bool onWheel(WheelEvent& event);
    virtual bool onKeyDown(KeyEvent& event);
    virtual bool onKeyUp(KeyEvent& event);
    virtual bool onTextInput(char32_t character);
    virtual void onImeComposition(std::string_view text);
    virtual void onImeEndComposition();

    // Client-area caret rectangle in DIP, used by the platform host to place
    // IME composition/candidate windows. Return an empty rect if not applicable.
    virtual Rect imeCaretRect();
    void notifyImePositionChanged();

    virtual void onFocusIn();
    virtual void onFocusOut();
    // A left-button press landed outside this widget's subtree. TextBox uses
    // this to submit without treating Tab/window deactivation as a click.
    virtual void onPointerPressOutside();
    virtual void onResize(Size size);
    virtual void onChildGeometryChanged(Widget& child);
    virtual void onCaptureLost();

protected:
    void paintTree(Painter& painter);

private:
    friend class Window;

    void setWindowRecursive(Window* window);

    Widget* parent_ = nullptr;
    Window* window_ = nullptr;
    std::vector<std::unique_ptr<Widget>> children_;
    std::unique_ptr<Layout> layout_;
    Rect bounds_;
    Size preferredSize_{120.0f, 32.0f};
    Size minSize_{};
    Size maxSize_{std::numeric_limits<float>::max(),
                  std::numeric_limits<float>::max()};
    std::string name_;
    std::string tooltip_;

    bool visible_ = true;
    bool autoWidth_ = false;
    bool autoHeight_ = false;
    bool layoutSuspended_ = false;
    bool layoutPending_ = false;
    mutable bool sizeHintCacheValid_ = false;
    mutable Size sizeHintCache_{};
    bool hitTestEnabled_ = true;
    bool dragTransparent_ = false;
    bool enabled_ = true;
    bool focused_ = false;
    bool focusable_ = true;
    bool showFocusRing_ = true;
    bool clipToBounds_ = true;
    FocusPolicy focusPolicy_ = FocusPolicy::None;
    Cursor cursor_ = Cursor::Default;
};

}  // namespace crui
