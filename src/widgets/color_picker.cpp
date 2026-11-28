#include "crui/widgets/color_picker.h"

#include "crui/theme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "crui/popup.h"
#include "crui/widgets/button.h"
#include "crui/widgets/label.h"
#include "crui/widgets/panel.h"
#include "crui/widgets/text_input.h"
#include "crui/window.h"

namespace crui {
namespace {

float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

Color fromRgb(float r, float g, float b, float a) {
    return {clamp01(r), clamp01(g), clamp01(b), clamp01(a)};
}

HsvColor toHsv(Color color) {
    const float maxValue = std::max({color.r, color.g, color.b});
    const float minValue = std::min({color.r, color.g, color.b});
    const float delta = maxValue - minValue;
    HsvColor hsv;
    hsv.v = maxValue;
    hsv.s = maxValue <= 0.0f ? 0.0f : delta / maxValue;
    hsv.a = color.a;
    if (delta <= 0.0f) {
        return hsv;
    }
    if (maxValue == color.r) {
        hsv.h = 60.0f * std::fmod((color.g - color.b) / delta, 6.0f);
    } else if (maxValue == color.g) {
        hsv.h = 60.0f * ((color.b - color.r) / delta + 2.0f);
    } else {
        hsv.h = 60.0f * ((color.r - color.g) / delta + 4.0f);
    }
    if (hsv.h < 0.0f) {
        hsv.h += 360.0f;
    }
    return hsv;
}

Color fromHsv(float hue, float saturation, float value, float alpha) {
    hue = std::fmod(hue, 360.0f);
    if (hue < 0.0f) {
        hue += 360.0f;
    }
    saturation = clamp01(saturation);
    value = clamp01(value);
    const float c = value * saturation;
    const float x = c * (1.0f - std::fabs(std::fmod(hue / 60.0f, 2.0f) - 1.0f));
    const float m = value - c;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    if (hue < 60.0f) {
        r = c;
        g = x;
    } else if (hue < 120.0f) {
        r = x;
        g = c;
    } else if (hue < 180.0f) {
        g = c;
        b = x;
    } else if (hue < 240.0f) {
        g = x;
        b = c;
    } else if (hue < 300.0f) {
        r = x;
        b = c;
    } else {
        r = c;
        b = x;
    }
    return fromRgb(r + m, g + m, b + m, alpha);
}

HslColor toHsl(Color color) {
    const float maxValue = std::max({color.r, color.g, color.b});
    const float minValue = std::min({color.r, color.g, color.b});
    const float delta = maxValue - minValue;
    const float light = (maxValue + minValue) * 0.5f;
    HslColor hsl;
    hsl.l = light;
    hsl.a = color.a;
    if (delta <= 0.0f) {
        return hsl;
    }
    hsl.s = delta / (1.0f - std::fabs(2.0f * light - 1.0f));
    if (maxValue == color.r) {
        hsl.h = 60.0f * std::fmod((color.g - color.b) / delta, 6.0f);
    } else if (maxValue == color.g) {
        hsl.h = 60.0f * ((color.b - color.r) / delta + 2.0f);
    } else {
        hsl.h = 60.0f * ((color.r - color.g) / delta + 4.0f);
    }
    if (hsl.h < 0.0f) {
        hsl.h += 360.0f;
    }
    return hsl;
}

Color fromHsl(float hue, float saturation, float light, float alpha) {
    hue = std::fmod(hue, 360.0f);
    if (hue < 0.0f) {
        hue += 360.0f;
    }
    saturation = clamp01(saturation);
    light = clamp01(light);
    const float c = (1.0f - std::fabs(2.0f * light - 1.0f)) * saturation;
    const float x = c * (1.0f - std::fabs(std::fmod(hue / 60.0f, 2.0f) - 1.0f));
    const float m = light - c * 0.5f;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    if (hue < 60.0f) {
        r = c;
        g = x;
    } else if (hue < 120.0f) {
        r = x;
        g = c;
    } else if (hue < 180.0f) {
        g = c;
        b = x;
    } else if (hue < 240.0f) {
        g = x;
        b = c;
    } else if (hue < 300.0f) {
        r = x;
        b = c;
    } else {
        r = c;
        b = x;
    }
    return fromRgb(r + m, g + m, b + m, alpha);
}

std::string hexText(Color color) {
    const int r = static_cast<int>(clamp01(color.r) * 255.0f + 0.5f);
    const int g = static_cast<int>(clamp01(color.g) * 255.0f + 0.5f);
    const int b = static_cast<int>(clamp01(color.b) * 255.0f + 0.5f);
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", r, g, b);
    return buffer;
}

bool parseHex(std::string text, Color& result) {
    if (!text.empty() && text[0] == '#') {
        text.erase(text.begin());
    }
    if (text.size() == 3 || text.size() == 4) {
        std::string expanded;
        expanded.reserve(text.size() * 2);
        for (char character : text) {
            expanded.push_back(character);
            expanded.push_back(character);
        }
        text = std::move(expanded);
    }
    if (text.size() != 6 && text.size() != 8) {
        return false;
    }
    auto parseByte = [](const std::string& value, int offset, int& output) {
        char* end = nullptr;
        const long parsed = std::strtol(value.substr(offset, 2).c_str(), &end, 16);
        if (end == nullptr || *end != '\0') {
            return false;
        }
        output = static_cast<int>(parsed);
        return true;
    };
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 255;
    if (!parseByte(text, 0, r) || !parseByte(text, 2, g) || !parseByte(text, 4, b)) {
        return false;
    }
    if (text.size() == 8 && !parseByte(text, 6, a)) {
        return false;
    }
    result = fromRgb(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
    return true;
}

Color lighten(Color color, float amount) {
    return fromRgb(color.r + amount, color.g + amount, color.b + amount, color.a);
}

Color darken(Color color, float amount) {
    return fromRgb(color.r - amount, color.g - amount, color.b - amount, color.a);
}

void drawMarker(Painter& painter, Point point) {
    painter.strokeCircle(point, 5.0f, Color::white(), 2.0f);
    painter.strokeCircle(point, 6.0f, Color::black().withAlpha(0.5f), 1.0f);
}

float linearChannel(float channel) {
    return channel <= 0.03928f ? channel / 12.92f
                               : std::pow((channel + 0.055f) / 1.055f, 2.4f);
}

Color blendOver(Color foreground, Color background) {
    const float alpha = clamp01(foreground.a);
    return fromRgb(foreground.r * alpha + background.r * (1.0f - alpha),
                   foreground.g * alpha + background.g * (1.0f - alpha),
                   foreground.b * alpha + background.b * (1.0f - alpha),
                   1.0f);
}

float contrastRatio(Color foreground, Color background) {
    const Color blended = blendOver(foreground, background);
    const float luminance = 0.2126f * linearChannel(blended.r) +
                            0.7152f * linearChannel(blended.g) +
                            0.0722f * linearChannel(blended.b);
    const float backgroundLuminance = 0.2126f * linearChannel(background.r) +
                                      0.7152f * linearChannel(background.g) +
                                      0.0722f * linearChannel(background.b);
    const float lighter = std::max(luminance, backgroundLuminance);
    const float darker = std::min(luminance, backgroundLuminance);
    return (lighter + 0.05f) / (darker + 0.05f);
}

std::string contrastLabel(const char* backgroundName, float ratio) {
    const char* level = ratio >= 7.0f ? "AAA" : (ratio >= 4.5f ? "AA" : "未通过");
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "%s  %.2f:1  %s",
                  backgroundName, ratio, level);
    return buffer;
}

}  // namespace

class ColorPickerArea final : public Widget {
public:
    std::function<void(float, float)> changed;

    ColorPickerArea() {
        setPreferredSize({240.0f, 160.0f});
        setCursor(Cursor::Cross);
    }

    void setHue(float hue) {
        hue_ = hue;
        invalidate();
    }

    void setState(float saturation, float value) {
        saturation_ = clamp01(saturation);
        value_ = clamp01(value);
        invalidate();
    }

    float saturation() const { return saturation_; }
    float value() const { return value_; }

    void onPaint(Painter& painter) override {
        painter.setThemeColorMapping(false);
        const Rect rect{0.0f, 0.0f, width(), height()};
        painter.fillRect(rect, fromHsv(hue_, 1.0f, 1.0f, 1.0f));
        painter.fillLinearGradient(
            rect,
            {{0.0f, Color::white()}, {1.0f, Color::white().withAlpha(0.0f)}},
            true);
        painter.fillLinearGradient(
            rect,
            {{0.0f, Color::black().withAlpha(0.0f)}, {1.0f, Color::black()}},
            false);
        drawMarker(painter, {saturation_ * width(), (1.0f - value_) * height()});
        painter.setThemeColorMapping(true);
    }

    bool onMouseDown(MouseEvent& event) override {
        if (event.button != MouseButton::Left) {
            return false;
        }
        dragging_ = true;
        updateFrom(event.position);
        return true;
    }

    bool onMouseMove(MouseEvent& event) override {
        if (!dragging_) {
            return false;
        }
        updateFrom(event.position);
        return true;
    }

    bool onMouseUp(MouseEvent& event) override {
        if (event.button != MouseButton::Left || !dragging_) {
            return false;
        }
        dragging_ = false;
        return true;
    }

private:
    void updateFrom(Point point) {
        if (width() <= 0.0f || height() <= 0.0f) {
            return;
        }
        saturation_ = clamp01(point.x / width());
        value_ = 1.0f - clamp01(point.y / height());
        if (changed) {
            changed(saturation_, value_);
        }
        invalidate();
    }

    float hue_ = 0.0f;
    float saturation_ = 1.0f;
    float value_ = 1.0f;
    bool dragging_ = false;
};

class ColorPickerHue final : public Widget {
public:
    std::function<void(float)> changed;

    ColorPickerHue() {
        setPreferredSize({16.0f, 160.0f});
        setCursor(Cursor::Hand);
    }

    void setHue(float hue) {
        hue_ = std::clamp(hue, 0.0f, 360.0f);
        invalidate();
    }

    void onPaint(Painter& painter) override {
        painter.setThemeColorMapping(false);
        const std::vector<std::pair<float, Color>> stops = {
            {0.0f, fromHsv(0.0f, 1.0f, 1.0f, 1.0f)},
            {1.0f / 6.0f, fromHsv(60.0f, 1.0f, 1.0f, 1.0f)},
            {2.0f / 6.0f, fromHsv(120.0f, 1.0f, 1.0f, 1.0f)},
            {3.0f / 6.0f, fromHsv(180.0f, 1.0f, 1.0f, 1.0f)},
            {4.0f / 6.0f, fromHsv(240.0f, 1.0f, 1.0f, 1.0f)},
            {5.0f / 6.0f, fromHsv(300.0f, 1.0f, 1.0f, 1.0f)},
            {1.0f, fromHsv(360.0f, 1.0f, 1.0f, 1.0f)},
        };
        painter.fillLinearGradient({0.0f, 0.0f, width(), height()}, stops, false);
        const float y = (hue_ / 360.0f) * height();
        painter.drawLine({0.0f, y}, {width(), y}, Color::white(), 2.0f);
        painter.drawLine({0.0f, y + 1.0f}, {width(), y + 1.0f},
                         Color::black().withAlpha(0.5f), 1.0f);
        painter.setThemeColorMapping(true);
    }

    bool onMouseDown(MouseEvent& event) override {
        if (event.button != MouseButton::Left) {
            return false;
        }
        dragging_ = true;
        updateFrom(event.position);
        return true;
    }

    bool onMouseMove(MouseEvent& event) override {
        if (!dragging_) {
            return false;
        }
        updateFrom(event.position);
        return true;
    }

    bool onMouseUp(MouseEvent& event) override {
        if (event.button != MouseButton::Left || !dragging_) {
            return false;
        }
        dragging_ = false;
        return true;
    }

private:
    void updateFrom(Point point) {
        hue_ = height() > 0.0f ? clamp01(point.y / height()) * 360.0f : 0.0f;
        if (changed) {
            changed(hue_);
        }
        invalidate();
    }

    float hue_ = 0.0f;
    bool dragging_ = false;
};

class ColorPreview final : public Panel {
public:
    void onPaint(Painter& painter) override {
        painter.setThemeColorMapping(false);
        Panel::onPaint(painter);
        painter.setThemeColorMapping(true);
    }
};

class ColorPickerAlpha final : public Widget {
public:
    std::function<void(float)> changed;

    ColorPickerAlpha() {
        setPreferredSize({16.0f, 160.0f});
        setCursor(Cursor::Hand);
    }

    void setColor(Color color) {
        color_ = color;
        invalidate();
    }

    void setAlpha(float alpha) {
        alpha_ = clamp01(alpha);
        color_.a = alpha_;
        invalidate();
    }

    void onPaint(Painter& painter) override {
        painter.setThemeColorMapping(false);
        const float cell = 8.0f;
        for (float y = 0.0f; y < height(); y += cell) {
            for (float x = 0.0f; x < width(); x += cell) {
                const bool light = (static_cast<int>(x / cell) +
                                    static_cast<int>(y / cell)) % 2 == 0;
                painter.fillRect({x, y, cell, cell},
                                 light ? Color::hex(0x334155) : Color::hex(0x1E293B));
            }
        }
        const Color opaque = fromRgb(color_.r, color_.g, color_.b, 1.0f);
        painter.fillLinearGradient(
            {0.0f, 0.0f, width(), height()},
            {{0.0f, opaque.withAlpha(0.0f)}, {1.0f, opaque}},
            false);
        const float y = (1.0f - alpha_) * height();
        painter.drawLine({0.0f, y}, {width(), y}, Color::white(), 2.0f);
        painter.setThemeColorMapping(true);
    }

    bool onMouseDown(MouseEvent& event) override {
        if (event.button != MouseButton::Left) {
            return false;
        }
        dragging_ = true;
        updateFrom(event.position);
        return true;
    }

    bool onMouseMove(MouseEvent& event) override {
        if (!dragging_) {
            return false;
        }
        updateFrom(event.position);
        return true;
    }

    bool onMouseUp(MouseEvent& event) override {
        if (event.button != MouseButton::Left || !dragging_) {
            return false;
        }
        dragging_ = false;
        return true;
    }

private:
    void updateFrom(Point point) {
        alpha_ = height() > 0.0f ? 1.0f - clamp01(point.y / height()) : 1.0f;
        color_.a = alpha_;
        if (changed) {
            changed(alpha_);
        }
        invalidate();
    }

    Color color_ = Color::white();
    float alpha_ = 1.0f;
    bool dragging_ = false;
};

ColorPicker::ColorPicker(Color color) : color_(color) {
    style_.font.size = 12.0f;
    setPreferredSize({220.0f, 36.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    const HsvColor hsv = toHsv(color_);
    hue_ = hsv.h;
    palette_ = {
        Color::hex(0x5B8CFF), Color::hex(0x38BDF8), Color::hex(0x22C55E),
        Color::hex(0xEAB308), Color::hex(0xF97316), Color::hex(0xEF4444),
        Color::hex(0xEC4899), Color::hex(0xA855F7), Color::hex(0x8B5CF6),
        Color::hex(0x94A3B8), Color::hex(0xE7EEFB), Color::hex(0x111827),
    };
}

void ColorPicker::setColor(Color color, bool notify) {
    color_ = color;
    const HsvColor hsv = toHsv(color_);
    if (hsv.s > 0.001f) {
        hue_ = hsv.h;
    }
    invalidate();
    syncUi();
    if (notify) {
        colorChanged.emit(color_);
    }
}

void ColorPicker::setRgb(const RgbColor& color, bool notify) {
    setColor(fromRgb(color.r / 255.0f,
                     color.g / 255.0f,
                     color.b / 255.0f,
                     color.a),
             notify);
}

void ColorPicker::setHsv(const HsvColor& color, bool notify) {
    hue_ = color.h;
    setColor(fromHsv(color.h, color.s, color.v, color.a), notify);
}

void ColorPicker::setHsl(const HslColor& color, bool notify) {
    hue_ = color.h;
    setColor(fromHsl(color.h, color.s, color.l, color.a), notify);
}

bool ColorPicker::setHex(std::string_view text, bool notify) {
    Color parsed;
    if (!parseHex(std::string(text), parsed)) {
        return false;
    }
    setColor(parsed, notify);
    return true;
}

void ColorPicker::setAlpha(float alpha, bool notify) {
    color_.a = clamp01(alpha);
    invalidate();
    syncUi();
    if (notify) {
        colorChanged.emit(color_);
    }
}

RgbColor ColorPicker::rgb() const {
    return {static_cast<int>(clamp01(color_.r) * 255.0f + 0.5f),
            static_cast<int>(clamp01(color_.g) * 255.0f + 0.5f),
            static_cast<int>(clamp01(color_.b) * 255.0f + 0.5f),
            color_.a};
}

HsvColor ColorPicker::hsv() const {
    return toHsv(color_);
}

HslColor ColorPicker::hsl() const {
    return toHsl(color_);
}

std::string ColorPicker::hex() const {
    return hexText(color_);
}

void ColorPicker::setPalette(std::vector<Color> palette) {
    if (!palette.empty()) {
        palette_ = std::move(palette);
    }
}

void ColorPicker::setStyle(const ColorPickerStyle& style) {
    style_ = style;
    invalidate();
}

bool ColorPicker::ensurePopup() {
    if (popup_ != nullptr) {
        return true;
    }
    Window* owner = window();
    if (owner == nullptr) {
        return false;
    }
    popup_ = owner->addChild<Popup>();
    popup_->setBackground(Theme::colors().surfaceAlt);
    popup_->setBorder(Theme::colors().border, 1.0f);
    popup_->setCornerRadius(10.0f);
    buildPopup();
    return true;
}

void ColorPicker::buildPopup() {
    if (popup_ == nullptr) {
        return;
    }
    popup_->clearChildren();

    area_ = popup_->addChild<ColorPickerArea>();
    area_->setBounds(16.0f, 16.0f, 240.0f, 160.0f);
    area_->changed = [this](float saturation, float value) {
        color_ = fromHsv(hue_, saturation, value, color_.a);
        invalidate();
        syncUi();
        colorChanged.emit(color_);
    };

    hueBar_ = popup_->addChild<ColorPickerHue>();
    hueBar_->setBounds(270.0f, 16.0f, 16.0f, 160.0f);
    hueBar_->changed = [this](float hue) {
        hue_ = hue;
        color_ = fromHsv(hue_, area_->saturation(), area_->value(), color_.a);
        invalidate();
        syncUi();
        colorChanged.emit(color_);
    };

    alphaBar_ = popup_->addChild<ColorPickerAlpha>();
    alphaBar_->setBounds(292.0f, 16.0f, 16.0f, 160.0f);
    alphaBar_->changed = [this](float alpha) {
        color_.a = alpha;
        invalidate();
        syncUi();
        colorChanged.emit(color_);
    };

    auto* preview = popup_->addChild<ColorPreview>();
    preview_ = preview;
    preview_->setBounds(16.0f, 190.0f, 48.0f, 48.0f);
    preview_->setCornerRadius(8.0f);
    preview_->setBorder(Color::hex(0x64748B), 1.0f);

    TextInputStyle hexStyle;
    hexStyle.background = Theme::colors().surface;
    hexStyle.border = Theme::colors().border;
    hexStyle.focusBorder = Theme::colors().accent;
    hexStyle.text = Theme::colors().text;
    hexStyle.placeholder = Theme::colors().textMuted;
    hexStyle.font.size = 13.0f;
    hex_ = popup_->addChild<TextBox>();
    hex_->setStyle(hexStyle);
    hex_->setPlaceholder("#RRGGBB");
    hex_->setBounds(76.0f, 196.0f, 250.0f, 36.0f);
    hex_->textChanged.connect([this](const std::string&) {
        if (!syncing_) {
            Color parsed;
            if (parseHex(hex_->text(), parsed)) {
                setColor(parsed);
            }
        }
    });
    hex_->submitted.connect([this] {
        Color parsed;
        if (parseHex(hex_->text(), parsed)) {
            setColor(parsed);
        }
    });

    values_ = popup_->addChild<Label>("", 10.5f, 500);
    values_->setColor(Theme::colors().textMuted);
    values_->setBounds(16.0f, 248.0f, 320.0f, 18.0f);

    contrastWhite_ = popup_->addChild<Label>("", 10.0f, 500);
    contrastWhite_->setColor(Theme::colors().textMuted);
    contrastWhite_->setBounds(16.0f, 270.0f, 320.0f, 16.0f);

    contrastBlack_ = popup_->addChild<Label>("", 10.0f, 500);
    contrastBlack_->setColor(Theme::colors().textMuted);
    contrastBlack_->setBounds(16.0f, 288.0f, 320.0f, 16.0f);

    auto* presetTitle = popup_->addChild<Label>("预设", 10.0f, 500);
    presetTitle->setColor(Theme::colors().textMuted);
    presetTitle->setBounds(16.0f, 312.0f, 80.0f, 14.0f);

    for (std::size_t i = 0; i < palette_.size() && i < 12; ++i) {
        const Color color = palette_[i];
        ButtonStyle swatchStyle;
        swatchStyle.background = color;
        swatchStyle.hoverBackground = lighten(color, 0.12f);
        swatchStyle.pressedBackground = darken(color, 0.12f);
        swatchStyle.textColor = Color::transparent();
        swatchStyle.cornerRadius = 5.0f;
        auto* swatch = popup_->addChild<Button>("");
        swatch->setStyle(swatchStyle);
        swatch->setBounds(16.0f + static_cast<float>(i) * 28.0f, 332.0f, 24.0f, 24.0f);
        swatch->clicked.connect([this, color] { setColor(color); });
    }

    done_ = popup_->addChild<Button>("完成");
    done_->setBounds(268.0f, 384.0f, 76.0f, 32.0f);
    ButtonStyle doneStyle;
    doneStyle.background = Theme::colors().accent;
    doneStyle.hoverBackground = lighten(Theme::colors().accent, 0.10f);
    doneStyle.pressedBackground = darken(Theme::colors().accent, 0.10f);
    doneStyle.textColor = Color::white();
    doneStyle.cornerRadius = 7.0f;
    doneStyle.font.size = 11.0f;
    done_->setStyle(doneStyle);
    done_->clicked.connect([this] {
        if (popup_ != nullptr) {
            popup_->close();
        }
        setFocus();
    });

    syncUi();
}

void ColorPicker::syncUi() {
    if (popup_ == nullptr) {
        return;
    }
    syncing_ = true;
    const HsvColor hsv = toHsv(color_);
    hue_ = hsv.s > 0.001f ? hsv.h : hue_;
    if (area_ != nullptr) {
        area_->setHue(hue_);
        area_->setState(hsv.s, hsv.v);
    }
    if (hueBar_ != nullptr) {
        hueBar_->setHue(hue_);
    }
    if (alphaBar_ != nullptr) {
        alphaBar_->setColor(color_);
        alphaBar_->setAlpha(color_.a);
    }
    if (preview_ != nullptr) {
        preview_->setBackground(color_);
    }
    if (hex_ != nullptr) {
        hex_->setText(hexText(color_), false);
    }
    if (values_ != nullptr) {
        const RgbColor rgb = this->rgb();
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "RGB  %d, %d, %d   Alpha %d%%",
                      rgb.r, rgb.g, rgb.b,
                      static_cast<int>(color_.a * 100.0f + 0.5f));
        values_->setText(buffer);
    }

    const float whiteRatio = contrastRatio(color_, Color::white());
    const float blackRatio = contrastRatio(color_, Color::black());
    if (contrastWhite_ != nullptr) {
        contrastWhite_->setText(contrastLabel("白底", whiteRatio));
        contrastWhite_->setColor(whiteRatio >= 4.5f ? Color::hex(0x45D6A4)
                                                    : Color::hex(0x8A9AB7));
    }
    if (contrastBlack_ != nullptr) {
        contrastBlack_->setText(contrastLabel("黑底", blackRatio));
        contrastBlack_->setColor(blackRatio >= 4.5f ? Color::hex(0x45D6A4)
                                                    : Color::hex(0x8A9AB7));
    }
    syncing_ = false;
}

void ColorPicker::openPopup() {
    if (!ensurePopup()) {
        return;
    }
    syncUi();
    const float width = 360.0f;
    const float popupHeight = 432.0f;
    const Point origin = mapToWindow({0.0f, height()});
    Window* owner = window();
    float y = origin.y;
    if (owner != nullptr && y + popupHeight > owner->height()) {
        y = std::max(0.0f, origin.y - popupHeight - height() - 4.0f);
    }
    const float x = owner != nullptr
                        ? std::max(0.0f, std::min(origin.x, owner->width() - width))
                        : origin.x;
    popup_->open({x, y, width, popupHeight});
    owner->setFocusWidget(this);
}

void ColorPicker::onPaint(Painter& painter) {
    const float radius = std::max(
        0.0f, std::min(Theme::controlRadius(style_.cornerRadius, width(), height()),
                       std::min(width(), height()) * 0.5f));
    painter.fillRoundRect({0.0f, 0.0f, width(), height()}, radius, style_.background);
    painter.strokeRoundRect({0.5f, 0.5f, std::max(0.0f, width() - 1.0f),
                             std::max(0.0f, height() - 1.0f)},
                            std::max(0.0f, radius - 0.5f),
                            hasFocus() ? style_.focusBorder : style_.border,
                            hasFocus() ? 1.5f : 1.0f);

    const float swatchSize = std::min(20.0f, std::max(10.0f, height() - 12.0f));
    painter.setThemeColorMapping(false);
    painter.fillRoundRect({10.0f, (height() - swatchSize) * 0.5f, swatchSize, swatchSize},
                          4.0f,
                          color_);
    painter.setThemeColorMapping(true);
    painter.strokeRoundRect({10.0f, (height() - swatchSize) * 0.5f, swatchSize, swatchSize},
                            4.0f,
                            Color::hex(0x64748B),
                            1.0f);

    TextStyle text;
    text.font = style_.font;
    text.color = style_.text;
    text.align = TextAlign::Left;
    text.valign = TextVAlign::Middle;
    painter.drawText(hexText(color_),
                     {40.0f, 0.0f, std::max(0.0f, width() - 58.0f), height()},
                     text);
}

bool ColorPicker::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    setFocus();
    openPopup();
    return true;
}

bool ColorPicker::onKeyDown(KeyEvent& event) {
    if (!enabled()) {
        return false;
    }
    if (event.key == Key::Space || event.key == Key::Enter) {
        openPopup();
        return true;
    }
    return false;
}

void ColorPicker::onFocusIn() {
    invalidate();
}

void ColorPicker::onFocusOut() {
    invalidate();
}

}  // namespace crui
