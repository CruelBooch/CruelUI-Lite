#include "crui/overlay.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "crui/animation.h"

#include "crui/layout.h"
#include "crui/widgets/button.h"
#include "crui/widgets/label.h"
#include "crui/widgets/panel.h"
#include "crui/window.h"

namespace crui {
namespace {

struct ToastPalette {
    Color accent;
    std::string title;
};

ToastPalette toastPalette(ToastKind kind) {
    switch (kind) {
        case ToastKind::Success:
            return {Color::hex(0x45D6A4), "成功"};
        case ToastKind::Warning:
            return {Color::hex(0xFBBF24), "警告"};
        case ToastKind::Error:
            return {Color::hex(0xF87171), "错误"};
        case ToastKind::Info:
        default:
            return {Color::hex(0x5B8CFF), "提示"};
    }
}

class ToastView final : public Panel {
public:
    ToastView(std::string text, const ToastOptions& options)
        : duration_(std::max(0.4f, options.durationSeconds)),
          accent_(toastPalette(options.kind).accent),
          kind_(options.kind),
          customPainter_(options.customPainter) {
        const ToastPalette palette = toastPalette(kind_);
        setBackground(Color::hex(0x101A2C));
        setBorder(Color::hex(0x2A3B59), 1.0f);
        setCornerRadius(12.0f);

        title_ = addChild<Label>(palette.title, 11.5f, 600);
        title_->setColor(palette.accent);
        title_->setPreferredSize({180.0f, 18.0f});

        message_ = addChild<Label>(std::move(text), 12.0f, 500);
        message_->setColor(Color::hex(0xE7EEFB));
        message_->setWrap(true);
        message_->setPreferredSize({250.0f, 20.0f});

        close_ = addChild<Button>("×");
        ButtonStyle closeStyle;
        closeStyle.background = Color::transparent();
        closeStyle.hoverBackground = Color::hex(0x1D2B47);
        closeStyle.pressedBackground = Color::hex(0x26395A);
        closeStyle.textColor = Color::hex(0x8A9AB7);
        closeStyle.cornerRadius = 7.0f;
        closeStyle.font.size = 14.0f;
        close_->setStyle(closeStyle);
        close_->setPreferredSize({24.0f, 24.0f});
        close_->clicked.connect([this] { dismiss(); });
    }

    void setOnDismissed(std::function<void()> callback) {
        onDismissed_ = std::move(callback);
    }

    void animateToY(float targetY) {
        if (height() <= 0.0f) {
            return;
        }
        slide_.start(y(), targetY, 0.22f, Easing::EaseOutCubic);
        if (!slide_.running()) {
            setBounds(x(), targetY, width(), height());
        } else {
            requestAnimation();
        }
    }

    void dismiss() {
        if (dismissed_ || dismissing_) {
            return;
        }
        dismissing_ = true;
        const float targetX = (window() != nullptr ? window()->width() : x() + width()) + 24.0f;
        exit_.start(x(), targetX, 0.18f, Easing::EaseOutCubic);
        if (!exit_.running()) {
            finishDismiss();
        } else {
            requestAnimation();
        }
    }

    void layoutContent() {
        if (title_ != nullptr) {
            title_->setBounds(44.0f, 12.0f, 230.0f, 18.0f);
        }
        if (message_ != nullptr) {
            message_->setBounds(44.0f, 33.0f, width() - 80.0f, 28.0f);
        }
        if (close_ != nullptr) {
            close_->setBounds(width() - 34.0f, 10.0f, 24.0f, 24.0f);
        }
    }

    void onResize(Size size) override {
        (void)size;
        layoutContent();
    }

    void onPaint(Painter& painter) override {
        Panel::onPaint(painter);
        const float progress = 1.0f - std::min(1.0f, age_ / duration_);
        if (customPainter_) {
            customPainter_(painter, {0.0f, 0.0f, width(), height()}, kind_, progress);
            return;
        }

        const Point center{22.0f, height() * 0.5f};
        painter.fillCircle(center, 10.0f, accent_.withAlpha(0.18f));
        painter.strokeCircle(center, 10.0f, accent_, 1.0f);
        if (kind_ == ToastKind::Success) {
            painter.drawLine({center.x - 4.0f, center.y + 0.5f},
                             {center.x - 1.0f, center.y + 3.5f},
                             accent_, 1.6f);
            painter.drawLine({center.x - 1.0f, center.y + 3.5f},
                             {center.x + 4.5f, center.y - 3.0f},
                             accent_, 1.6f);
        } else if (kind_ == ToastKind::Info) {
            painter.drawLine({center.x, center.y - 5.0f},
                             {center.x, center.y - 2.5f},
                             accent_, 1.6f);
            painter.drawLine({center.x, center.y - 0.5f},
                             {center.x, center.y + 5.0f},
                             accent_, 1.6f);
        } else {
            painter.drawLine({center.x, center.y - 5.0f},
                             {center.x, center.y + 2.0f},
                             accent_, 1.6f);
            painter.fillCircle({center.x, center.y + 5.0f}, 1.0f, accent_);
        }

        // Circular remaining-time indicator on the right edge.
        const Point ringCenter{width() - 36.0f, 48.0f};
        constexpr float kPi = 3.14159265f;
        constexpr float kStart = -kPi * 0.5f;
        constexpr float kFull = kPi * 2.0f;
        constexpr float kRadius = 11.0f;
        painter.strokeCircle(ringCenter, kRadius, Color::hex(0x2A3B59), 2.0f);
        if (progress > 0.0f) {
            const int segments = std::max(1, static_cast<int>(48.0f * progress));
            const float sweep = kFull * progress;
            for (int i = 0; i < segments; ++i) {
                const float a0 = kStart + sweep * static_cast<float>(i) /
                                             static_cast<float>(segments);
                const float a1 = kStart + sweep * static_cast<float>(i + 1) /
                                             static_cast<float>(segments);
                painter.drawLine({ringCenter.x + std::cos(a0) * kRadius,
                                  ringCenter.y + std::sin(a0) * kRadius},
                                 {ringCenter.x + std::cos(a1) * kRadius,
                                  ringCenter.y + std::sin(a1) * kRadius},
                                 accent_,
                                 2.0f);
            }
        }
    }

    bool onAnimationFrame(float deltaSeconds) override {
        if (dismissing_) {
            if (exit_.running()) {
                exit_.tick(deltaSeconds);
                setBounds(exit_.value(), y(), width(), height());
                return true;
            }
            finishDismiss();
            return false;
        }

        bool active = false;
        if (slide_.running()) {
            slide_.tick(deltaSeconds);
            setBounds(x(), slide_.value(), width(), height());
            active = true;
        }
        age_ += std::max(0.0f, deltaSeconds);
        if (age_ >= duration_) {
            dismiss();
            return active;
        }
        invalidate();
        return true;
    }

private:
    void finishDismiss() {
        if (dismissed_) {
            return;
        }
        dismissed_ = true;
        setVisible(false);
        auto callback = std::move(onDismissed_);
        onDismissed_ = nullptr;
        if (callback) {
            callback();
        }
    }

    float age_ = 0.0f;
    float duration_ = 2.4f;
    Color accent_;
    ToastKind kind_ = ToastKind::Info;
    std::function<void(Painter&, const Rect&, ToastKind, float)> customPainter_;
    Animation slide_;
    Animation exit_;
    std::function<void()> onDismissed_;
    bool dismissed_ = false;
    bool dismissing_ = false;
    Label* title_ = nullptr;
    Label* message_ = nullptr;
    Button* close_ = nullptr;
};

class TooltipView final : public Panel {
public:
    TooltipView(std::string text, float durationSeconds)
        : duration_(durationSeconds) {
        setBackground(Color::hex(0x1A263A));
        setBorder(Color::hex(0x34465F), 1.0f);
        setCornerRadius(7.0f);
        label_ = addChild<Label>(std::move(text), 10.5f, 400);
        label_->setColor(Color::hex(0xD6E2F5));
        label_->setWrap(false);
        // Tooltips are non-interactive; letting them enter hit testing makes
        // Window hover the tooltip and then destroy it in the same move.
        setHitTestEnabled(false);
    }

    void layoutContent() {
        if (label_ != nullptr) {
            label_->setBounds(9.0f, 4.0f, std::max(0.0f, width() - 18.0f),
                              std::max(0.0f, height() - 8.0f));
        }
    }

    void onResize(Size size) override {
        (void)size;
        layoutContent();
    }

    void onPaint(Painter& painter) override {
        Panel::onPaint(painter);
    }

    bool onAnimationFrame(float deltaSeconds) override {
        if (duration_ <= 0.0f) {
            return false;
        }
        age_ += std::max(0.0f, deltaSeconds);
        if (age_ >= duration_) {
            setVisible(false);
            return false;
        }
        return true;
    }

private:
    Label* label_ = nullptr;
    float age_ = 0.0f;
    float duration_ = 0.0f;
};

struct ToastQueue {
    std::vector<ToastView*> toasts;
};

std::unordered_map<Window*, ToastQueue>& toastMap() {
    static std::unordered_map<Window*, ToastQueue> map;
    return map;
}

void reflowToasts(Window& window) {
    auto& map = toastMap();
    auto found = map.find(&window);
    if (found == map.end()) {
        return;
    }
    auto& queue = found->second;
    float bottom = window.height() - 24.0f;
    for (auto it = queue.toasts.rbegin(); it != queue.toasts.rend(); ++it) {
        ToastView* toast = *it;
        if (toast == nullptr || !toast->visible()) {
            continue;
        }
        const float y = std::max(8.0f, bottom - toast->height());
        toast->animateToY(y);
        bottom = y - 10.0f;
    }
}

std::unordered_map<Window*, TooltipView*>& tooltipMap() {
    static std::unordered_map<Window*, TooltipView*> map;
    return map;
}

}  // namespace

void Toast::show(Window& window, std::string text, float durationSeconds, ToastKind kind) {
    ToastOptions options;
    options.durationSeconds = durationSeconds;
    options.kind = kind;
    show(window, std::move(text), options);
}

void Toast::show(Window& window, std::string text, const ToastOptions& options) {
    auto& map = toastMap();
    auto& queue = map[&window];

    // Drop hidden entries left behind by timed-out toasts.
    for (auto it = queue.toasts.begin(); it != queue.toasts.end();) {
        if (*it == nullptr || !(*it)->visible()) {
            if (*it != nullptr && (*it)->parent() == &window) {
                window.removeChild(*it);
            }
            it = queue.toasts.erase(it);
        } else {
            ++it;
        }
    }

    while (queue.toasts.size() >= 3) {
        ToastView* oldest = queue.toasts.front();
        queue.toasts.erase(queue.toasts.begin());
        if (oldest != nullptr && oldest->parent() == &window) {
            window.removeChild(oldest);
        }
    }

    auto* toast = window.addChild<ToastView>(std::move(text), options);
    const float width = std::min(340.0f, std::max(160.0f, window.width() - 40.0f));
    const float x = std::max(8.0f, window.width() - width - 24.0f);
    toast->setBounds(x, window.height() + 12.0f, width, 76.0f);
    toast->layoutContent();
    toast->setOnDismissed([&window] { reflowToasts(window); });
    queue.toasts.push_back(toast);
    toast->raise();
    reflowToasts(window);
    toast->requestAnimation();
}

void Toast::hide(Window& window) {
    auto& map = toastMap();
    auto found = map.find(&window);
    if (found == map.end()) {
        return;
    }
    for (ToastView* toast : found->second.toasts) {
        if (toast != nullptr && toast->parent() == &window) {
            window.removeChild(toast);
        }
    }
    map.erase(found);
}

namespace {

void positionTooltip(Window& window, TooltipView& tooltip, Point position) {
    const float width = tooltip.width();
    const float height = tooltip.height();
    float x = position.x + 12.0f;
    float y = position.y + 18.0f;
    if (x + width > window.width() - 8.0f) {
        x = position.x - width - 12.0f;
    }
    if (y + height > window.height() - 8.0f) {
        y = position.y - height - 10.0f;
    }
    x = std::clamp(x, 8.0f, std::max(8.0f, window.width() - width - 8.0f));
    y = std::clamp(y, 8.0f, std::max(8.0f, window.height() - height - 8.0f));
    tooltip.setBounds(x, y, width, height);
}

}  // namespace

void Tooltip::show(Window& window,
                   std::string text,
                   Point windowPosition,
                   float durationSeconds) {
    hide(window);
    Font font;
    font.size = 10.5f;
    const float measured = window.measureText(text, font).width;
    const float width = std::clamp(measured + 18.0f, 60.0f, 260.0f);
    auto* tooltip = window.addChild<TooltipView>(std::move(text), durationSeconds);
    tooltip->setBounds(0.0f, 0.0f, width, 28.0f);
    positionTooltip(window, *tooltip, windowPosition);
    tooltip->raise();
    tooltipMap()[&window] = tooltip;
    if (durationSeconds > 0.0f) {
        tooltip->requestAnimation();
    }
}

void Tooltip::follow(Window& window, Point windowPosition) {
    auto& map = tooltipMap();
    auto it = map.find(&window);
    if (it == map.end() || it->second == nullptr ||
        it->second->parent() != &window || !it->second->visible()) {
        return;
    }
    positionTooltip(window, *it->second, windowPosition);
}

void Tooltip::hide(Window& window) {
    auto& map = tooltipMap();
    auto it = map.find(&window);
    if (it == map.end()) {
        return;
    }
    if (it->second != nullptr && it->second->parent() == &window) {
        window.removeChild(it->second);
    }
    map.erase(it);
}

namespace {

class RippleRevealView;
RippleRevealView* g_themeRippleView = nullptr;
bool g_genericRevealActive = false;
constexpr float kThemeGraceSeconds = 0.65f;

class RippleRevealView final : public Widget {
public:
    using Action = std::function<void()>;

    RippleRevealView(Window* owner,
                     Point origin,
                     float maxRadius,
                     float durationSeconds,
                     Action apply,
                     Action finished,
                     Action destroyed)
        : owner_(owner),
          origin_(origin),
          maxRadius_(maxRadius),
          duration_(std::max(0.01f, durationSeconds)),
          apply_(std::move(apply)),
          finished_(std::move(finished)),
          destroyed_(std::move(destroyed)) {
        setFocusable(false);
        setHitTestEnabled(false);
        animation_.start(0.0f, 1.0f, duration_, Easing::EaseOutCubic);
    }

    ~RippleRevealView() override {
        if (destroyed_) {
            destroyed_();
        }
    }

    void beginTheme(ThemeMode oldMode, ThemeMode newMode) {
        themeMode_ = true;
        themeOld_ = oldMode;
        themeNew_ = newMode;
        themeWanted_ = newMode;
    }

    void retargetTheme(ThemeMode target) {
        if (!themeMode_) {
            return;
        }
        themeWanted_ = target;
        graceRemaining_ = 0.0f;
        if (!switched_) {
            cancelled_ = target == themeOld_;
            return;
        }
        const float destination = target == themeOld_ ? 0.0f : 1.0f;
        if (destination > 0.0f && Theme::mode() == themeOld_) {
            // We may still be in the post-reverse grace window with the old
            // palette active; re-arm the new palette before expanding again.
            Theme::setMode(themeNew_);
            if (window() != nullptr) {
                window()->setDarkTitleBar(themeNew_ == ThemeMode::Dark);
            }
        }
        const float distance = std::abs(destination - animation_.value());
        // Short corrections stay snappy; a full reversal still reads smoothly.
        const float duration = 0.08f + 0.18f * distance;
        animation_.start(animation_.value(), destination, duration,
                         Easing::EaseOutCubic);
        if (window() != nullptr) {
            window()->invalidate();
        }
        requestAnimation();
    }

    bool onAnimationFrame(float deltaSeconds) override {
        if (themeMode_) {
            if (animation_.running()) {
                animation_.tick(deltaSeconds);
                if (!animation_.running()) {
                    // Keep the overlay alive briefly after reaching the target.
                    // A click inside this grace window retargets the same
                    // circle instead of creating a new transition.
                    if (themeWanted_ == themeOld_) {
                        // At radius 0 the old frame covers everything again;
                        // apply the old palette now so the titlebar icon and
                        // native frame match what the user is seeing.
                        Theme::setMode(themeOld_);
                        if (window() != nullptr) {
                            window()->setDarkTitleBar(themeOld_ == ThemeMode::Dark);
                        }
                    }
                    graceRemaining_ = kThemeGraceSeconds;
                }
                invalidate();
                return true;
            }
            if (graceRemaining_ > 0.0f) {
                graceRemaining_ -= std::max(0.0f, deltaSeconds);
                if (graceRemaining_ <= 0.0f) {
                    finish();
                    return false;
                }
                return true;
            }
            finish();
            return false;
        }

        if (!animation_.running()) {
            finish();
            return false;
        }
        animation_.tick(deltaSeconds);
        if (!animation_.running()) {
            finish();
            return false;
        }
        invalidate();
        return true;
    }

    void onPaint(Painter& painter) override {
        if (!requested_) {
            requested_ = true;
            painter.captureThemeSnapshot();
            return;
        }

        if (!switched_) {
            captured_ = painter.hasThemeSnapshot();
            if (captured_ || ++waitFrames_ > 3) {
                if (themeMode_ && cancelled_) {
                    finish();
                    return;
                }
                if (apply_) {
                    auto apply = std::move(apply_);
                    apply_ = nullptr;
                    apply();
                }
                animation_.start(0.0f, 1.0f, duration_, Easing::EaseOutCubic);
                switched_ = true;
                if (window() != nullptr) {
                    window()->invalidate();
                }
            }
            return;
        }

        const float t = std::clamp(animation_.value(), 0.0f, 1.0f);
        const float radius = maxRadius_ * t;
        if (radius <= 0.0f) {
            return;
        }

        if (captured_) {
            painter.drawThemeSnapshotOutsideCircle(origin_, radius);
            return;
        }

        const ThemeColors& colors = Theme::colors();
        painter.strokeCircle(origin_, radius, colors.accent.withAlpha(0.42f), 2.0f);
        if (radius > 12.0f) {
            painter.strokeCircle(origin_, radius * 0.86f,
                                 colors.accentSoft.withAlpha(0.18f), 1.0f);
        }
    }

private:
    void finish() {
        if (finishedOnce_) {
            return;
        }
        finishedOnce_ = true;
        setVisible(false);
        if (themeMode_ && switched_ && themeWanted_ == themeOld_) {
            Theme::setMode(themeOld_);
            if (window() != nullptr) {
                window()->setDarkTitleBar(themeOld_ == ThemeMode::Dark);
                window()->invalidate();
            }
        }
        // Once the transition has completed, its destruction must not clear a
        // newer transition that may have been queued from the finished_ hook.
        destroyed_ = nullptr;
        if (finished_) {
            auto finished = std::move(finished_);
            finished_ = nullptr;
            finished();
        }
    }

    Window* owner_ = nullptr;
    Point origin_;
    float maxRadius_ = 0.0f;
    float duration_ = 0.55f;
    float graceRemaining_ = 0.0f;
    Action apply_;
    Action finished_;
    Action destroyed_;
    bool requested_ = false;
    bool switched_ = false;
    bool cancelled_ = false;
    bool finishedOnce_ = false;
    bool captured_ = false;
    bool themeMode_ = false;
    ThemeMode themeOld_ = ThemeMode::Dark;
    ThemeMode themeNew_ = ThemeMode::Dark;
    ThemeMode themeWanted_ = ThemeMode::Dark;
    int waitFrames_ = 0;
    Animation animation_;
};

float rippleRadius(Window& window, Point origin) {
    return std::max(
        {std::hypot(origin.x, origin.y),
         std::hypot(window.width() - origin.x, origin.y),
         std::hypot(origin.x, window.height() - origin.y),
         std::hypot(window.width() - origin.x, window.height() - origin.y)});
}

void startThemeRipple(Window& window,
                      Point origin,
                      ThemeMode target,
                      float durationSeconds) {
    auto* ripple = window.addChild<RippleRevealView>(
        &window, origin, rippleRadius(window, origin) + 4.0f, durationSeconds,
        [&window, target] {
            Theme::setMode(target);
            window.setDarkTitleBar(target == ThemeMode::Dark);
            window.invalidate();
        },
        [] { g_themeRippleView = nullptr; },
        [] { g_themeRippleView = nullptr; });
    g_themeRippleView = ripple;
    ripple->beginTheme(Theme::mode(), target);
    ripple->setBounds(0.0f, 0.0f, window.width(), window.height());
    ripple->raise();
    ripple->requestAnimation();
    window.invalidate();
}

}  // namespace

void ThemeRipple::play(Window& window,
                       Point origin,
                       ThemeMode target,
                       float durationSeconds) {
    if (g_genericRevealActive) {
        return;
    }
    if (!animationsEnabled()) {
        Theme::setRequestedMode(target);
        Theme::setMode(target);
        window.setDarkTitleBar(target == ThemeMode::Dark);
        window.invalidate();
        return;
    }
    if (g_themeRippleView != nullptr) {
        Theme::setRequestedMode(target);
        g_themeRippleView->retargetTheme(target);
        return;
    }
    Theme::setRequestedMode(target);
    startThemeRipple(window, origin, target, durationSeconds);
}

void RippleReveal::play(Window& window,
                        Point origin,
                        std::function<void()> apply,
                        float durationSeconds) {
    if (g_themeRippleView != nullptr || g_genericRevealActive) {
        return;
    }
    if (!animationsEnabled()) {
        if (apply) {
            apply();
        }
        window.invalidate();
        return;
    }
    g_genericRevealActive = true;
    auto* ripple = window.addChild<RippleRevealView>(
        &window, origin, rippleRadius(window, origin) + 4.0f, durationSeconds,
        std::move(apply),
        [] { g_genericRevealActive = false; },
        [] { g_genericRevealActive = false; });
    ripple->setBounds(0.0f, 0.0f, window.width(), window.height());
    ripple->raise();
    ripple->requestAnimation();
    window.invalidate();
}

void RippleReveal::play(Widget& target,
                        Point localOrigin,
                        std::function<void()> apply,
                        float durationSeconds) {
    Window* window = target.window();
    if (window == nullptr) {
        return;
    }
    play(*window, target.mapToWindow(localOrigin), std::move(apply),
         durationSeconds);
}

}  // namespace crui
