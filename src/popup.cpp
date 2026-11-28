#include "crui/popup.h"

#include "crui/window.h"

namespace crui {

Popup::Popup() {
    setVisible(false);
    setFocusPolicy(FocusPolicy::StrongFocus);
    setClipToBounds(true);
}

Popup::~Popup() {
    open_ = false;
}

void Popup::open(const Rect& windowBounds, bool modal) {
    Window* owner = window();
    if (owner == nullptr) {
        return;
    }
    if (open_) {
        close();
    }

    owner->openPopup(*this);
    modal_ = modal;
    targetBounds_ = windowBounds;
    if (!modal && animationsEnabled()) {
        setBounds({windowBounds.x,
                   windowBounds.y - 6.0f,
                   windowBounds.width,
                   windowBounds.height});
        openAnimation_.start(0.0f, 1.0f, 0.14f, Easing::EaseOutCubic);
        if (openAnimation_.running()) {
            requestAnimation();
        }
    } else {
        setBounds(windowBounds);
    }
    setVisible(true);
    raise();
    open_ = true;
    setFocus();
    invalidate();
}

void Popup::close() {
    if (!open_) {
        return;
    }
    open_ = false;
    openAnimation_.stop();
    setVisible(false);
    if (window() != nullptr) {
        window()->closePopup(*this);
    }
    closed.emit();
}

bool Popup::onKeyDown(KeyEvent& event) {
    if (event.key == Key::Escape) {
        close();
        return true;
    }
    return false;
}

bool Popup::onAnimationFrame(float deltaSeconds) {
    if (!openAnimation_.running()) {
        return false;
    }
    openAnimation_.tick(deltaSeconds);
    const float t = openAnimation_.value();
    setBounds({targetBounds_.x,
               targetBounds_.y - 6.0f * (1.0f - t),
               targetBounds_.width,
               targetBounds_.height});
    if (!openAnimation_.running()) {
        setBounds(targetBounds_);
    }
    return openAnimation_.running();
}

}  // namespace crui
