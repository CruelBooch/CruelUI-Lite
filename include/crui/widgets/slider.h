#pragma once

#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct SliderStyle {
    Color track = Color::hex(0xE2E8F0);
    Color fill = Color::hex(0x2563EB);
    Color thumb = Color::white();
    Color thumbBorder = Color::hex(0x2563EB);
    float trackHeight = 6.0f;
    float thumbRadius = 9.0f;
};

class Slider : public Widget {
public:
    explicit Slider(float value = 0.5f);

    Signal<float> valueChanged;

    void setValue(float value, bool notify = true);
    float value() const { return value_; }

    void setStyle(const SliderStyle& style);
    const SliderStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseMove(MouseEvent& event) override;
    bool onMouseUp(MouseEvent& event) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    bool onKeyDown(KeyEvent& event) override;
    void onCaptureLost() override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    void updateFromPosition(float x);

    SliderStyle style_;
    float value_ = 0.5f;
    bool hovered_ = false;
    bool dragging_ = false;
};

}  // namespace crui
