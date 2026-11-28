#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

class Popup;
class Panel;
class Button;
class Label;
class TextBox;
class ColorPickerArea;
class ColorPickerHue;
class ColorPickerAlpha;

struct RgbColor {
    int r = 0;
    int g = 0;
    int b = 0;
    float a = 1.0f;
};

struct HsvColor {
    float h = 0.0f;
    float s = 0.0f;
    float v = 0.0f;
    float a = 1.0f;
};

struct HslColor {
    float h = 0.0f;
    float s = 0.0f;
    float l = 0.0f;
    float a = 1.0f;
};

struct ColorPickerStyle {
    Color background = Color::hex(0x0A111E);
    Color border = Color::hex(0x34465F);
    Color focusBorder = Color::hex(0x5B8CFF);
    Color text = Color::hex(0xE7EEFB);
    Font font;
    float cornerRadius = 9.0f;
};

// Chrome-style visual picker: saturation/value field, hue bar, alpha bar,
// hex field and presets. Color models are programmatic interfaces, not tabs.
class ColorPicker final : public Widget {
public:
    explicit ColorPicker(Color color = Color::hex(0x5B8CFF));

    Signal<Color> colorChanged;

    Color color() const { return color_; }
    void setColor(Color color, bool notify = true);

    void setRgb(const RgbColor& color, bool notify = true);
    void setHsv(const HsvColor& color, bool notify = true);
    void setHsl(const HslColor& color, bool notify = true);
    bool setHex(std::string_view text, bool notify = true);
    void setAlpha(float alpha, bool notify = true);

    RgbColor rgb() const;
    HsvColor hsv() const;
    HslColor hsl() const;
    std::string hex() const;

    const std::vector<Color>& palette() const { return palette_; }
    void setPalette(std::vector<Color> palette);

    void setStyle(const ColorPickerStyle& style);
    const ColorPickerStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onKeyDown(KeyEvent& event) override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    bool ensurePopup();
    void buildPopup();
    void openPopup();
    void syncUi();

    ColorPickerStyle style_;
    Color color_;
    float hue_ = 0.0f;
    std::vector<Color> palette_;
    Popup* popup_ = nullptr;
    Panel* preview_ = nullptr;
    Label* values_ = nullptr;
    Label* contrastWhite_ = nullptr;
    Label* contrastBlack_ = nullptr;
    TextBox* hex_ = nullptr;
    ColorPickerArea* area_ = nullptr;
    ColorPickerHue* hueBar_ = nullptr;
    ColorPickerAlpha* alphaBar_ = nullptr;
    Button* done_ = nullptr;
    bool syncing_ = false;
};

}  // namespace crui
