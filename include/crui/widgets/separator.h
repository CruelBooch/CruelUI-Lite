#pragma once

#include "crui/painter.h"
#include "crui/widget.h"

namespace crui {

class Separator final : public Widget {
public:
    enum class Orientation { Horizontal, Vertical };

    explicit Separator(Orientation orientation = Orientation::Horizontal);

    void setOrientation(Orientation orientation);
    Orientation orientation() const { return orientation_; }

    void setColor(Color color);
    const Color& color() const { return color_; }

    void setThickness(float thickness);

    void onPaint(Painter& painter) override;

private:
    Orientation orientation_ = Orientation::Horizontal;
    Color color_ = Color::hex(0x1E2B42);
    float thickness_ = 1.0f;
};

}  // namespace crui
