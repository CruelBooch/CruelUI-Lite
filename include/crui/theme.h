#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "crui/color.h"

namespace crui {

enum class ThemeMode {
    Dark,
    Light,
};

struct ThemeColors {
    Color window;
    Color sidebar;
    Color surface;
    Color surfaceAlt;
    Color border;
    Color text;
    Color textMuted;
    Color hover;
    Color selected;
    Color accent;
    Color accentSoft;
    Color danger;
    Color success;
};

// 主题形状 token：圆角、边框和标题栏高度。
// Theme shape tokens: radii, border width, and titlebar height.
struct ThemeShape {
    float cardRadius = 14.0f;
    float controlRadius = 9.0f;
    float smallRadius = 6.0f;
    float borderWidth = 1.0f;
    float titleBarHeight = 44.0f;
};

// Process-wide palette and paint-time color mapping. Widgets keep their own
// explicit styles; the painter maps the stock dark palette to the active light
// palette so an existing retained tree can switch themes without being rebuilt.
class Theme final {
public:
    static ThemeMode mode() { return mode_; }
    // Last target requested by a transition, even while the visible palette is
    // still catching up. Rapid clicks should toggle relative to this value.
    static ThemeMode requestedMode() { return requestedMode_; }
    static void setRequestedMode(ThemeMode mode) { requestedMode_ = mode; }
    static bool isDark() { return mode_ == ThemeMode::Dark; }
    static const ThemeColors& colors() { return colors_; }
    static Color accent() { return accent_; }
    static std::uint32_t revision() { return revision_; }

    // Windows subscribe so palette/shape changes repaint without every caller
    // manually walking the window list.
    static int addListener(std::function<void()> listener) {
        const int id = nextListenerId_++;
        listeners_.emplace_back(id, std::move(listener));
        return id;
    }

    static void removeListener(int id) {
        listeners_.erase(
            std::remove_if(listeners_.begin(), listeners_.end(),
                           [id](const auto& item) { return item.first == id; }),
            listeners_.end());
    }

    static void setMode(ThemeMode mode) {
        if (mode_ == mode) {
            return;
        }
        mode_ = mode;
        requestedMode_ = mode;
        custom_ = false;
        rebuild();
        notify();
    }

    static void setAccent(Color accent) {
        if (accent == accent_) {
            return;
        }
        accent_ = accent;
        custom_ = false;
        rebuild();
        notify();
    }

    // Applies a complete user-supplied palette without rebuilding it from a
    // mode/accent pair. Callers are responsible for invalidating their windows.
    static void setColors(const ThemeColors& colors) {
        colors_ = colors;
        accent_ = colors.accent;
        custom_ = true;
        ++revision_;
        notify();
    }

    static void clearCustomColors() {
        if (!custom_) {
            return;
        }
        custom_ = false;
        rebuild();
        notify();
    }

    static bool hasCustomColors() { return custom_; }

    static const ThemeShape& shape() { return shape_; }
    static bool hasCustomShape() { return customShape_; }

    // Shape helpers keep explicit circles/pills intact while letting the
    // global theme override regular card/control radii.
    static float cardRadius(float fallback) {
        return customShape_ ? shape_.cardRadius : fallback;
    }

    static float controlRadius(float fallback, float width, float height) {
        if (!customShape_) {
            return fallback;
        }
        const float maximum = std::min(width, height) * 0.5f;
        if (fallback >= maximum - 0.25f) {
            return fallback;
        }
        return std::min(shape_.controlRadius, maximum);
    }

    static float borderWidth(float fallback) {
        return customShape_ ? std::max(0.0f, shape_.borderWidth) : fallback;
    }

    static float smallRadius(float fallback) {
        return customShape_ ? shape_.smallRadius : fallback;
    }

    // Shape tokens are independent from color mode/accent. Like setColors,
    // callers should invalidate their windows after changing them.
    static void setShape(const ThemeShape& shape) {
        shape_ = shape;
        customShape_ = true;
        ++revision_;
        notify();
    }

    static void clearCustomShape() {
        shape_ = ThemeShape{};
        customShape_ = false;
        ++revision_;
        notify();
    }

    static Color mapColor(Color color) {
        if (color.a <= 0.0f) {
            return color;
        }
        if (custom_) {
            // A custom palette should also remap the stock dark colors used by
            // built-in widgets, otherwise only accent changes would be visible.
            if (isActivePaletteColor(color)) {
                return color;
            }
            const Color mapped = mapKnownLight(color);
            return mapped != color ? mapped : mapAccent(color);
        }
        if (mode_ == ThemeMode::Dark) {
            return mapAccent(color);
        }
        if (isActivePaletteColor(color)) {
            return color;
        }

        const Color mapped = mapKnownLight(color);
        if (mapped != color) {
            return mapped;
        }

        const float maxChannel = std::max({color.r, color.g, color.b});
        const float minChannel = std::min({color.r, color.g, color.b});
        const float luminance = 0.2126f * color.r + 0.7152f * color.g +
                                0.0722f * color.b;
        const float saturation =
            maxChannel > 0.0f ? (maxChannel - minChannel) / maxChannel : 0.0f;

        // Pure white is commonly used for text on accent fills; keep it.
        if (luminance > 0.96f && color.a >= 0.99f) {
            return color;
        }
        // Dark navy/neutral surfaces become soft light surfaces.
        if (luminance < 0.30f) {
            const float tint = 0.90f;
            return {color.r + (1.0f - color.r) * tint,
                    color.g + (1.0f - color.g) * tint,
                    color.b + (1.0f - color.b) * tint,
                    color.a};
        }
        // Light neutral text becomes dark text. Saturated accents stay.
        if (luminance > 0.55f && saturation < 0.30f) {
            const Color ink = colors_.text;
            const float tint = 0.84f;
            return {color.r + (ink.r - color.r) * tint,
                    color.g + (ink.g - color.g) * tint,
                    color.b + (ink.b - color.b) * tint,
                    color.a};
        }
        return color;
    }

private:
    static void notify() {
        // Copy so a listener may unsubscribe while being notified.
        const auto snapshot = listeners_;
        for (const auto& item : snapshot) {
            if (item.second) {
                item.second();
            }
        }
    }

    static constexpr Color darkWindow() { return Color::hex(0x080D18); }
    static constexpr Color darkSidebar() { return Color::hex(0x0D1422); }
    static constexpr Color darkSurface() { return Color::hex(0x101A2C); }
    static constexpr Color darkBorder() { return Color::hex(0x1E2B42); }
    static constexpr Color darkText() { return Color::hex(0xE7EEFB); }
    static constexpr Color darkMuted() { return Color::hex(0x8A9AB7); }
    static constexpr Color darkHover() { return Color::hex(0x17233A); }

    static Color mix(Color a, Color b, float t) {
        return {a.r + (b.r - a.r) * t,
                a.g + (b.g - a.g) * t,
                a.b + (b.b - a.b) * t,
                a.a + (b.a - a.a) * t};
    }

    static bool sameRgb(Color a, Color b) {
        return std::abs(a.r - b.r) < 0.002f && std::abs(a.g - b.g) < 0.002f &&
               std::abs(a.b - b.b) < 0.002f;
    }

    static Color preserveAlpha(Color mapped, Color source) {
        return mapped.withAlpha(source.a);
    }

    static bool isActivePaletteColor(Color color) {
        return sameRgb(color, colors_.window) || sameRgb(color, colors_.sidebar) ||
               sameRgb(color, colors_.surface) || sameRgb(color, colors_.surfaceAlt) ||
               sameRgb(color, colors_.border) || sameRgb(color, colors_.text) ||
               sameRgb(color, colors_.textMuted) || sameRgb(color, colors_.hover) ||
               sameRgb(color, colors_.selected) || sameRgb(color, colors_.accent) ||
               sameRgb(color, colors_.accentSoft) || sameRgb(color, colors_.danger) ||
               sameRgb(color, colors_.success);
    }

    static Color mapAccent(Color color) {
        if (sameRgb(color, Color::hex(0x5B8CFF))) {
            return preserveAlpha(accent_, color);
        }
        if (sameRgb(color, Color::hex(0xB9D0FF))) {
            return preserveAlpha(colors_.accentSoft, color);
        }
        return color;
    }

    static Color mapKnownLight(Color color) {
        if (sameRgb(color, darkWindow())) return preserveAlpha(colors_.window, color);
        if (sameRgb(color, darkSidebar())) return preserveAlpha(colors_.sidebar, color);
        if (sameRgb(color, darkSurface())) return preserveAlpha(colors_.surface, color);
        if (sameRgb(color, darkBorder())) return preserveAlpha(colors_.border, color);
        if (sameRgb(color, Color::hex(0x1B2740))) return preserveAlpha(colors_.border, color);
        if (sameRgb(color, darkText())) return preserveAlpha(colors_.text, color);
        if (sameRgb(color, Color::hex(0xC4D1E6))) return preserveAlpha(colors_.text, color);
        if (sameRgb(color, darkMuted())) return preserveAlpha(colors_.textMuted, color);
        if (sameRgb(color, Color::hex(0x5D6D89))) return preserveAlpha(colors_.textMuted, color);
        if (sameRgb(color, darkHover())) return preserveAlpha(colors_.hover, color);
        if (sameRgb(color, Color::hex(0x5B8CFF))) return preserveAlpha(colors_.accent, color);
        if (sameRgb(color, Color::hex(0xB9D0FF))) return preserveAlpha(colors_.accentSoft, color);
        if (sameRgb(color, Color::hex(0x45D6A4))) return preserveAlpha(colors_.success, color);
        return color;
    }

    static ThemeColors build(ThemeMode mode, Color accent) {
        ThemeColors colors;
        if (mode == ThemeMode::Dark) {
            colors.window = darkWindow();
            colors.sidebar = darkSidebar();
            colors.surface = darkSurface();
            colors.surfaceAlt = Color::hex(0x0C1626);
            colors.border = darkBorder();
            colors.text = darkText();
            colors.textMuted = darkMuted();
            colors.hover = darkHover();
            colors.selected = mix(accent, Color::hex(0x101A2C), 0.78f);
            colors.accent = accent;
            colors.accentSoft = mix(accent, Color::white(), 0.62f);
            colors.danger = Color::hex(0xFF6B6B);
            colors.success = Color::hex(0x45D6A4);
        } else {
            colors.window = Color::hex(0xF2F5FA);
            colors.sidebar = Color::hex(0xFFFFFF);
            colors.surface = Color::hex(0xFFFFFF);
            colors.surfaceAlt = Color::hex(0xF7F9FD);
            colors.border = Color::hex(0xD9E1EC);
            colors.text = Color::hex(0x182235);
            colors.textMuted = Color::hex(0x65758D);
            colors.hover = Color::hex(0xEAF0F8);
            colors.selected = mix(accent, Color::white(), 0.78f);
            colors.accent = accent;
            colors.accentSoft = mix(accent, Color::hex(0x101828), 0.38f);
            colors.danger = Color::hex(0xC93B3B);
            colors.success = Color::hex(0x16835E);
        }
        return colors;
    }

    static void rebuild() {
        colors_ = build(mode_, accent_);
        ++revision_;
    }

    inline static ThemeMode mode_ = ThemeMode::Dark;
    inline static ThemeMode requestedMode_ = ThemeMode::Dark;
    inline static Color accent_ = Color::hex(0x5B8CFF);
    inline static ThemeColors colors_ = build(ThemeMode::Dark, accent_);
    inline static std::uint32_t revision_ = 0;
    inline static bool custom_ = false;
    inline static ThemeShape shape_;
    inline static bool customShape_ = false;
    inline static std::vector<std::pair<int, std::function<void()>>> listeners_;
    inline static int nextListenerId_ = 1;
};

}  // namespace crui
