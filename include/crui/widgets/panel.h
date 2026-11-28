#pragma once

#include "crui/color.h"
#include "crui/widget.h"

namespace crui {

class Panel : public Widget {
public:
    Panel();

    void setBackground(Color color) {
        background_ = color;
        invalidate();
    }
    const Color& background() const { return background_; }

    void setBorder(Color color, float width = 1.0f) {
        borderColor_ = color;
        borderWidth_ = width;
        invalidate();
    }
    const Color& borderColor() const { return borderColor_; }
    float borderWidth() const { return borderWidth_; }

    void setCornerRadius(float radius) {
        cornerRadius_ = radius;
        invalidate();
    }
    float cornerRadius() const { return cornerRadius_; }

    void onPaint(Painter& painter) override;

private:
    Color background_ = Color::transparent();
    Color borderColor_ = Color::transparent();
    float borderWidth_ = 1.0f;
    float cornerRadius_ = 8.0f;
};

}  // namespace crui
