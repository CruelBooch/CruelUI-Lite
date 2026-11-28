#pragma once

#include "crui/animation.h"
#include "crui/signal.h"
#include "crui/widgets/panel.h"

namespace crui {

// Lightweight in-window overlay hosted directly by Window (not a native
// top-level HWND). Bounds are in window coordinates, including the titlebar.
class Popup final : public Panel {
public:
    Popup();
    ~Popup() override;

    void open(const Rect& windowBounds, bool modal = false);
    void close();
    bool isOpen() const { return open_; }
    bool modal() const { return modal_; }

    void setCloseOnOutsideClick(bool enabled) { closeOnOutsideClick_ = enabled; }
    bool closeOnOutsideClick() const { return closeOnOutsideClick_; }

    Signal<> closed;

    bool onKeyDown(KeyEvent& event) override;
    bool onAnimationFrame(float deltaSeconds) override;

private:
    bool open_ = false;
    bool modal_ = false;
    bool closeOnOutsideClick_ = true;
    Rect targetBounds_;
    Animation openAnimation_;
};

}  // namespace crui
