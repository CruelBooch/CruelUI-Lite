#pragma once

#include <cstdint>

namespace crui {

struct Color {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    constexpr Color() = default;
    constexpr Color(float r_, float g_, float b_, float a_ = 1.0f) : r(r_), g(g_), b(b_), a(a_) {}

    static constexpr Color hex(std::uint32_t rgb, float alpha = 1.0f) {
        return {static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f,
                static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f,
                static_cast<float>(rgb & 0xFFu) / 255.0f,
                alpha};
    }

    static constexpr Color rgba(std::uint32_t rgba) {
        return {static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f,
                static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f,
                static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f,
                static_cast<float>(rgba & 0xFFu) / 255.0f};
    }

    static constexpr Color transparent() { return {0.0f, 0.0f, 0.0f, 0.0f}; }
    static constexpr Color white() { return {1.0f, 1.0f, 1.0f, 1.0f}; }
    static constexpr Color black() { return {0.0f, 0.0f, 0.0f, 1.0f}; }

    constexpr Color withAlpha(float alpha) const { return {r, g, b, alpha}; }
    constexpr bool opaque() const { return a >= 1.0f; }
    constexpr bool visible() const { return a > 0.0f; }

    constexpr bool operator==(const Color& other) const {
        return r == other.r && g == other.g && b == other.b && a == other.a;
    }

    constexpr bool operator!=(const Color& other) const { return !(*this == other); }
};

}  // namespace crui
