#pragma once

#include <string>

#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

struct SpinBoxStyle {
    Color background = Color::hex(0x0A111E);
    Color border = Color::hex(0x34465F);
    Color focusBorder = Color::hex(0x5B8CFF);
    Color text = Color::hex(0xE7EEFB);
    Color button = Color::hex(0x142033);
    Color buttonHover = Color::hex(0x1D2B47);
    Color arrow = Color::hex(0xB9D0FF);
    Font font;
    float cornerRadius = 9.0f;
};

class SpinBox final : public Widget {
public:
    explicit SpinBox(int value = 0, int minimum = 0, int maximum = 100, int step = 1);

    Signal<int> valueChanged;

    int value() const { return value_; }
    void setValue(int value, bool notify = true);
    int minimum() const { return minimum_; }
    int maximum() const { return maximum_; }
    void setRange(int minimum, int maximum);
    int step() const { return step_; }
    void setStep(int step);

    void setStyle(const SpinBoxStyle& style);
    const SpinBoxStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseMove(MouseEvent& event) override;
    void onMouseLeave() override;
    bool onWheel(WheelEvent& event) override;
    bool onKeyDown(KeyEvent& event) override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    void stepBy(int delta);
    int partAt(Point position) const;
    void commitEdit();

    SpinBoxStyle style_;
    int value_ = 0;
    int minimum_ = 0;
    int maximum_ = 100;
    int step_ = 1;
    int hoveredPart_ = 0;
    std::string editBuffer_;
    bool editing_ = false;
};

}  // namespace crui
