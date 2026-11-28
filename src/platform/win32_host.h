#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>

#include "crui/geometry.h"
#include "crui/window.h"
#include "render/d2d_painter.h"

namespace crui {

class Window;

class Win32Host {
public:
    Win32Host(Window* owner, int width, int height, const std::string& title);
    ~Win32Host();

    Win32Host(const Win32Host&) = delete;
    Win32Host& operator=(const Win32Host&) = delete;

    void detach();

    void show();
    void hide();
    void close();
    void invalidate();
    void invalidate(const Rect& rect);
    void requestAnimation();
    void stopAnimation();
    bool isVisible() const;
    void setCloseToTray(bool enabled);
    bool closeToTray() const;

    void setTitle(const std::string& title);
    void setBackdropMaterial(BackdropMaterial material);
    void setMinimumSize(Size size);
    void setDarkTitleBar(bool enabled);
    void setCaptionButtons(bool minimize, bool maximize, bool close);
    void setSizeLocked(bool locked);
    void setWindowIcon(std::uintptr_t icon);

    Size measureText(std::string_view text, const Font& font);
    std::string clipboardText() const;
    bool setClipboardText(std::string_view text);
    void updateImePosition();

    void minimize();
    void toggleMaximize();
    bool isMaximized() const;

    void captureMouse(bool capture);
    void focusNative();
    HWND nativeHandle() const { return hwnd_; }
    void setOwnerWindow(HWND owner);
    void setNativeEnabled(bool enabled);
    void restoreNative();
    void requestRestoreIfMinimized();
    bool isMinimized() const;
    void setSystemMenuEnabled(bool enabled);

    void syncClientSize();

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    static void registerWindowClass();

    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void updateClientSize();
    void updateDpi();
    void applyBackdrop();
    void paint();
    void updateCursor();
    void centerWindow();

    Point clientToDip(POINT point) const;
    Point mousePositionDip(LPARAM lParam) const;

    HWND hwnd_ = nullptr;
    Window* owner_ = nullptr;
    D2DPainter painter_;
    float dpi_ = 96.0f;
    Size minimumSize_{360.0f, 240.0f};
    BackdropMaterial backdropMaterial_ = BackdropMaterial::None;
    bool trackingLeave_ = false;
    bool trackingNcLeave_ = false;
    bool sizeLocked_ = false;
    bool closeToTray_ = false;
    bool forceClose_ = false;
    char32_t pendingHighSurrogate_ = 0;
    bool updatingImePosition_ = false;
    std::thread frameThread_;
    std::atomic<bool> frameThreadRunning_{false};
    std::atomic<bool> framePending_{false};
    bool mouseCaptured_ = false;
    bool counted_ = false;
};

}  // namespace crui
