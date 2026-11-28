#pragma once

#include <string>

#include "crui/painter.h"
#include "crui/widget.h"

namespace crui {

class Label : public Widget {
public:
    explicit Label(std::string text, float fontSize = 14.0f, int weight = 400);

    void setText(std::string text);
    const std::string& text() const { return text_; }

    void setTextStyle(const TextStyle& style);
    const TextStyle& textStyle() const { return style_; }

    void setColor(Color color);
    void setAlign(TextAlign align, TextVAlign valign = TextVAlign::Middle);
    void setWrap(bool wrap);

    void onPaint(Painter& painter) override;
    Size sizeHint() const override;

private:
    std::string text_;
    TextStyle style_;
};

}  // namespace crui
