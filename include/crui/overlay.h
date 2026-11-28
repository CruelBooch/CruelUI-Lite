#pragma once

#include <functional>
#include <string>

#include "crui/geometry.h"
#include "crui/painter.h"
#include "crui/theme.h"

namespace crui {

class Widget;
class Window;

enum class ToastKind {
    Info,
    Success,
    Warning,
    Error,
};

struct ToastOptions {
    ToastKind kind = ToastKind::Info;
    float durationSeconds = 2.4f;

    // Optional decoration painter. It is called after the default background
    // and before the content labels, replacing the default icon/progress
    // decoration. progress goes from 1 (new) to 0 (expired).
    std::function<void(Painter&, const Rect&, ToastKind, float)> customPainter;
};

// Lightweight non-blocking overlays. Both are direct Window children rather
// than Popups, so they never steal the active popup / click-outside state.
class Toast {
public:
    static void show(Window& window,
                     std::string text,
                     float durationSeconds = 2.4f,
                     ToastKind kind = ToastKind::Info);
    static void show(Window& window, std::string text, const ToastOptions& options);
    static void hide(Window& window);
};

class Tooltip {
public:
    // durationSeconds <= 0 keeps the tooltip until hide() is called.
    static void show(Window& window,
                     std::string text,
                     Point windowPosition,
                     float durationSeconds = 3.5f);
    // Repositions a visible tooltip as the pointer moves.
    static void follow(Window& window, Point windowPosition);
    static void hide(Window& window);
};

class ThemeRipple {
public:
    // Queues theme changes when one is already running. Rapid clicks are
    // coalesced to the last requested target.
    static void play(Window& window,
                     Point origin,
                     ThemeMode target,
                     float durationSeconds = 0.55f);
};

class RippleReveal {
public:
    // Generic circular reveal for large controls. apply() runs once after the
    // old frame has been captured; it should restyle/rebuild the target.
    static void play(Window& window,
                     Point origin,
                     std::function<void()> apply,
                     float durationSeconds = 0.55f);
    static void play(Widget& target,
                     Point localOrigin,
                     std::function<void()> apply,
                     float durationSeconds = 0.55f);
};

}  // namespace crui
