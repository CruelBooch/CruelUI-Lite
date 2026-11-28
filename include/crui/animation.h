#pragma once

namespace crui {

// Process-wide animation switch, useful for "reduce motion" settings.
// Disabling it makes new tweens snap to their target and stops running tweens
// on their next tick.
bool animationsEnabled();
void setAnimationsEnabled(bool enabled);

enum class Easing {
    Linear,
    EaseOutCubic,
    EaseInOutCubic,
    EaseOutQuint,
    EaseInOutQuart,
    EaseOutBack,
    EaseOutBackSoft,
    EaseOutElastic,
};

// A tiny scalar tween. Widgets own Animation members and advance them from
// onAnimationFrame(); the Window timer drives the frames.
class Animation {
public:
    void start(float from,
               float to,
               float duration,
               Easing easing = Easing::EaseOutCubic);
    void start(float to, float duration, Easing easing = Easing::EaseOutCubic);
    void snapTo(float value);
    void stop();

    void tick(float deltaSeconds);

    bool running() const { return running_; }
    float value() const { return value_; }
    float progress() const { return progress_; }
    float target() const { return to_; }

private:
    float from_ = 0.0f;
    float to_ = 0.0f;
    float value_ = 0.0f;
    float duration_ = 0.0f;
    float elapsed_ = 0.0f;
    float progress_ = 1.0f;
    Easing easing_ = Easing::EaseOutCubic;
    bool running_ = false;
};

}  // namespace crui
