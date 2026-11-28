#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "crui/color.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

class Win32Host;
class Popup;

enum class CaptionButton { Minimize, Maximize, Close, Theme };

enum class BackdropMaterial {
    None,
    Acrylic,
    Mica,
    MicaAlt,
};

struct WindowOptions {
    bool minimizeButton = true;
    bool maximizeButton = true;
    bool closeButton = true;
    bool themeButton = true;
    bool sizeLocked = false;
    BackdropMaterial backdrop = BackdropMaterial::None;

    // Optional native HICON as std::uintptr_t. Zero means "use the executable's
    // icon resource ID 1, or the stock application icon".
    std::uintptr_t icon = 0;
};

struct TitleBarStyle {
    Color background = Color::white();
    Color topBorder = Color::hex(0xC8CDD5);
    Color border = Color::hex(0xE2E8F0);
    Color text = Color::hex(0x0F172A);
    Color inactiveText = Color::hex(0x94A3B8);
    Color iconBackground = Color::hex(0x2563EB);
    Color iconText = Color::white();
    Color buttonHover = Color::hex(0xF1F5F9);
    Color buttonPressed = Color::hex(0xE2E8F0);
    Color closeHover = Color::hex(0xE5484D);
    Color closePressed = Color::hex(0xC93A3F);
    Color closeGlyph = Color::white();
    Font titleFont;
    Font iconFont;
    float buttonWidth = 46.0f;

    TitleBarStyle() {
        titleFont.size = 13.0f;
        titleFont.weight = 600;
        iconFont.size = 15.0f;
        iconFont.weight = 800;
    }
};

// The native top-level window. It is also the root of the widget tree, so
// children can be added directly and the whole API stays QWidget-like:
//
//   crui::Window window(960, 640, "Demo");
//   auto* button = window.addChild<crui::Button>("Hello");
//
// The window uses a D2D-drawn custom title bar. The title strip is removed
// from the client layout via contentRect(); the platform layer still provides
// native moving, resizing, double-click maximize and the system menu through
// WM_NCHITTEST.
class Window : public Widget {
public:
    using TitleBarPainter = std::function<void(Painter&, const Rect& titleBar)>;
    using CaptionButtonHandler = std::function<void(CaptionButton)>;

    Window(int width, int height, std::string title, WindowOptions options = {});
    ~Window() override;

    void show();
    void hide();
    void close();
    bool isVisible() const;

    // When enabled, the window close button hides the window instead of
    // destroying it. Window::close() always closes for real.
    void setCloseToTray(bool enabled);
    bool closeToTray() const;

    // Native owner/parent used by independent modal dialogs.
    void setOwner(Window& owner);
    void setNativeEnabled(bool enabled);
    // Frameless windows: empty/non-interactive client area behaves as a native
    // caption and can be dragged without drawing a titlebar.
    void setClientDragEnabled(bool enabled) { clientDragEnabled_ = enabled; }
    bool clientDragEnabled() const { return clientDragEnabled_; }
    bool clientDragAt(Point windowPosition) const;
    // Removes/restores the native system menu and min/max boxes. Frameless
    // dialogs use this to avoid a second DWM-drawn close button.
    void setSystemMenuEnabled(bool enabled);

    void setTitle(std::string title);
    const std::string& title() const { return title_; }

    void setBackground(Color color);
    const Color& background() const { return background_; }

    void setBackdropMaterial(BackdropMaterial material);
    BackdropMaterial backdropMaterial() const { return backdropMaterial_; }

    void setTitleBarHeight(float height);
    float titleBarHeight() const { return titleBarHeight_; }

    void setTitleBarStyle(const TitleBarStyle& style);
    const TitleBarStyle& titleBarStyle() const { return titleBarStyle_; }

    const WindowOptions& options() const { return options_; }
    bool captionButtonVisible(CaptionButton button) const;
    void setCaptionButtonVisible(CaptionButton button, bool visible);
    Rect titleBarRect() const;
    Rect captionButtonRect(CaptionButton button) const;

    // Optional custom titlebar content. When set, the default icon/title/buttons
    // are not painted; the callback receives the titlebar rect and can use
    // captionButtonRect() for hit-aligned custom buttons.
    void setTitleBarPainter(TitleBarPainter painter);
    void clearTitleBarPainter();
    const TitleBarPainter& titleBarPainter() const { return titleBarPainter_; }

    // Bind caption buttons manually. When set, this replaces the default
    // minimize/maximize/close actions. The clicked signal is emitted either way.
    void setCaptionButtonHandler(CaptionButtonHandler handler);
    const CaptionButtonHandler& captionButtonHandler() const {
        return captionButtonHandler_;
    }
    Signal<CaptionButton> captionButtonClicked;

    // In-window overlay management. A Popup must be a direct child of Window.
    void openPopup(Popup& popup);
    void closePopup(Popup& popup);
    Popup* activePopup() const { return activePopup_; }

    void setIcon(std::uintptr_t icon);
    std::uintptr_t icon() const { return icon_; }

    void setMinimumSize(Size size);
    Size minimumSize() const { return minimumSize_; }

    // Prevents interactive resizing/maximizing while keeping the native frame
    // (and DWM shadow). The maximize caption button is hidden while locked.
    void setSizeLocked(bool locked);
    bool sizeLocked() const { return sizeLocked_; }

    // Kept for compatibility with the native-chrome version. With a custom
    // title bar this only affects the DWM frame/border.
    void setDarkTitleBar(bool enabled);

    void minimize();
    void restore();
    // Deferred until after the current close/activation messages settle.
    void restoreIfMinimizedDeferred();
    void toggleMaximize();
    bool isMaximized() const;
    bool isMinimized() const;

    // Repaints the whole window. The current implementation is intentionally
    // coarse; damage rectangles can be added behind this same API later.
    void invalidate();
    void invalidate(const Rect& rect);
    // Marks the root for a single layout pass before the next paint.
    void requestLayout();
    // Opt-in: coalesce geometry changes into the next paint. Default is the
    // synchronous behavior for compatibility.
    void setDeferredLayout(bool deferred);
    bool deferredLayout() const { return deferredLayout_; }
    void requestAnimation();

    void setFocusWidget(Widget* widget);
    Widget* focusWidget() const { return focused_; }
    void focusNext(bool backward = false);

    // Platform text measurement used by text controls and custom widgets.
    Size measureText(std::string_view text, const Font& font);

    // Platform clipboard helpers (UTF-8). Useful for text controls and apps.
    std::string clipboardText() const;
    bool setClipboardText(std::string_view text);

    // Reposition the IME composition/candidate window at the focused caret.
    void updateImePosition();
    Rect imeCaretRect();

    Rect contentRect() const override;

    Signal<> closed;

protected:
    void onPaint(Painter& painter) override;
    virtual void onPaintTitleBar(Painter& painter);

private:
    friend class Win32Host;
    friend class Widget;

    enum class TitleBarPart { None, Caption, Minimize, Maximize, Close, Theme };

    void paintClient(Painter& painter);
    void paintClient(Painter& painter, const Rect& dirty);
    void handleHostResize(float width, float height);
    void handleHostMouseMove(Point position);
    void handleHostTitleBarNcMouseMove(Point position);
    void handleHostTitleBarNcMouseDown(Point position);
    void handleHostTitleBarNcMouseUp(Point position);
    void handleHostMouseDown(Point position, MouseButton button, bool ctrl, bool shift, bool alt);
    void handleHostMouseUp(Point position, MouseButton button, bool ctrl, bool shift, bool alt);
    void handleHostMouseLeave();
    void handleHostWheel(Point position, float delta, bool ctrl, bool shift, bool alt);
    void handleHostKeyDown(Key key, bool repeat, bool ctrl, bool shift, bool alt);
    void handleHostKeyUp(Key key, bool repeat, bool ctrl, bool shift, bool alt);
    void handleHostTextInput(char32_t character);
    void handleHostImeComposition(std::string_view text);
    void handleHostImeEndComposition();
    void handleHostCaptureLost();
    void handleHostDestroyed();
    void handleHostDpiChanged();
    void handleHostActivate(bool active);
    void handleHostAnimationTick();

    Cursor cursorAt(Point windowPosition);
    void notifyWidgetStateChanged(Widget* widget);
    void notifyWidgetRemoved(Widget* widget);

    TitleBarPart titleBarPartAt(Point windowPosition) const;
    Rect titleBarButtonRect(TitleBarPart part) const;
    void performTitleBarAction(TitleBarPart part);

    bool isEffectivelyUsable(const Widget* widget) const;
    bool containsWidget(const Widget* root, const Widget* widget) const;
    Widget* focusCandidate(Widget* widget) const;
    void collectFocusable(Widget* widget, std::vector<Widget*>& out) const;

    MouseEvent makeMouseEvent(Widget* target,
                              Point windowPosition,
                              MouseButton button,
                              bool ctrl,
                              bool shift,
                              bool alt) const;
    WheelEvent makeWheelEvent(Widget* target,
                              Point windowPosition,
                              float delta,
                              bool ctrl,
                              bool shift,
                              bool alt) const;

    std::unique_ptr<Win32Host> host_;
    WindowOptions options_;
    std::uintptr_t icon_ = 0;
    std::string title_;
    TitleBarPainter titleBarPainter_;
    CaptionButtonHandler captionButtonHandler_;
    Color background_ = Color::hex(0xF4F6FB);
    BackdropMaterial backdropMaterial_ = BackdropMaterial::None;
    Size minimumSize_{360.0f, 240.0f};
    bool sizeLocked_ = false;
    bool darkTitleBar_ = false;
    int themeListener_ = 0;

    float titleBarHeight_ = 48.0f;
    TitleBarStyle titleBarStyle_;
    bool autoTitleBarStyle_ = true;
    bool clientDragEnabled_ = false;
    bool active_ = true;
    bool animationActive_ = false;
    bool animationRequested_ = false;
    bool layoutPending_ = false;
    bool deferredLayout_ = false;
    std::chrono::steady_clock::time_point lastAnimationTick_{};
    TitleBarPart titleBarHover_ = TitleBarPart::None;
    TitleBarPart titleBarPressed_ = TitleBarPart::None;

    Widget* focused_ = nullptr;
    Widget* hovered_ = nullptr;
    Widget* captured_ = nullptr;
    Popup* activePopup_ = nullptr;
};

}  // namespace crui
