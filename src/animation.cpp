#include "crui/animation.h"

#include <algorithm>
#include <cmath>

namespace crui {

namespace {

bool g_animationsEnabled = true;

float ease(Easing easing, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    switch (easing) {
        case Easing::Linear:
            return t;
        case Easing::EaseOutCubic: {
            const float inverse = 1.0f - t;
            return 1.0f - inverse * inverse * inverse;
        }
        case Easing::EaseInOutCubic:
            return t < 0.5f ? 4.0f * t * t * t
                            : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
        case Easing::EaseOutQuint: {
            const float inverse = 1.0f - t;
            return 1.0f - inverse * inverse * inverse * inverse * inverse;
        }
        case Easing::EaseInOutQuart: {
            if (t < 0.5f) {
                return 8.0f * t * t * t * t;
            }
            const float inverse = -2.0f * t + 2.0f;
            return 1.0f - inverse * inverse * inverse * inverse * 0.5f;
        }
        case Easing::EaseOutBack: {
            constexpr float c1 = 1.70158f;
            constexpr float c3 = c1 + 1.0f;
            const float inverse = t - 1.0f;
            return 1.0f + c3 * inverse * inverse * inverse +
                   c1 * inverse * inverse;
        }
        case Easing::EaseOutBackSoft: {
            constexpr float c1 = 0.70f;
            constexpr float c3 = c1 + 1.0f;
            const float inverse = t - 1.0f;
            return 1.0f + c3 * inverse * inverse * inverse +
                   c1 * inverse * inverse;
        }
        case Easing::EaseOutElastic: {
            if (t <= 0.0f) {
                return 0.0f;
            }
            if (t >= 1.0f) {
                return 1.0f;
            }
            constexpr float c4 = 2.0f * 3.14159265f / 3.0f;
            return std::pow(2.0f, -10.0f * t) *
                       std::sin((t * 10.0f - 0.75f) * c4) +
                   1.0f;
        }
    }
    return t;
}

}  // namespace

bool animationsEnabled() {
    return g_animationsEnabled;
}

void setAnimationsEnabled(bool enabled) {
    g_animationsEnabled = enabled;
}

void Animation::start(float from, float to, float duration, Easing easing) {
    if (!g_animationsEnabled || duration <= 0.0f || from == to) {
        snapTo(to);
        return;
    }
    from_ = from;
    to_ = to;
    value_ = from;
    duration_ = duration;
    elapsed_ = 0.0f;
    progress_ = 0.0f;
    easing_ = easing;
    running_ = true;
}

void Animation::start(float to, float duration, Easing easing) {
    start(value_, to, duration, easing);
}

void Animation::snapTo(float value) {
    from_ = value;
    to_ = value;
    value_ = value;
    elapsed_ = 0.0f;
    duration_ = 0.0f;
    progress_ = 1.0f;
    running_ = false;
}

void Animation::stop() {
    running_ = false;
    progress_ = 1.0f;
}

void Animation::tick(float deltaSeconds) {
    if (!running_) {
        return;
    }
    if (!g_animationsEnabled) {
        value_ = to_;
        progress_ = 1.0f;
        running_ = false;
        return;
    }
    elapsed_ += std::max(0.0f, deltaSeconds);
    const float raw = duration_ > 0.0f ? elapsed_ / duration_ : 1.0f;
    progress_ = std::clamp(raw, 0.0f, 1.0f);
    if (progress_ >= 1.0f) {
        value_ = to_;
        running_ = false;
        return;
    }
    value_ = from_ + (to_ - from_) * ease(easing_, progress_);
}

}  // namespace crui
