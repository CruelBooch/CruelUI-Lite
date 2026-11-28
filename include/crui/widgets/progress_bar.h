#pragma once

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct ProgressBarStyle {
    Color track = Color::hex(0xE2E8F0);
    Color fill = Color::hex(0x2563EB);
    float trackHeight = 8.0f;
};

class ProgressBar : public Widget {
public:
    explicit ProgressBar(float value = 0.0f);

    Signal<float> valueChanged;

    void setValue(float value, bool notify = true);
    float value() const { return value_; }

    void setStyle(const ProgressBarStyle& style);
    const ProgressBarStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onAnimationFrame(float deltaSeconds) override;

private:
    ProgressBarStyle style_;
    Animation fillAnimation_;
    float value_ = 0.0f;
};

}  // namespace crui
