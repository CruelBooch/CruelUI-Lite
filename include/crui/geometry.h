#pragma once

#include <algorithm>

namespace crui {

struct Point {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Point() = default;
    constexpr Point(float x_, float y_) : x(x_), y(y_) {}

    constexpr Point operator+(const Point& other) const { return {x + other.x, y + other.y}; }
    constexpr Point operator-(const Point& other) const { return {x - other.x, y - other.y}; }
};

struct Size {
    float width = 0.0f;
    float height = 0.0f;

    constexpr Size() = default;
    constexpr Size(float width_, float height_) : width(width_), height(height_) {}

    constexpr bool empty() const { return width <= 0.0f || height <= 0.0f; }
};

struct Insets {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    constexpr Insets() = default;
    constexpr explicit Insets(float all) : left(all), top(all), right(all), bottom(all) {}
    constexpr Insets(float left_, float top_, float right_, float bottom_)
        : left(left_), top(top_), right(right_), bottom(bottom_) {}

    constexpr float horizontal() const { return left + right; }
    constexpr float vertical() const { return top + bottom; }
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    constexpr Rect() = default;
    constexpr Rect(float x_, float y_, float width_, float height_)
        : x(x_), y(y_), width(width_), height(height_) {}

    static constexpr Rect fromLTRB(float left, float top, float right, float bottom) {
        return {left, top, right - left, bottom - top};
    }

    constexpr float left() const { return x; }
    constexpr float top() const { return y; }
    constexpr float right() const { return x + width; }
    constexpr float bottom() const { return y + height; }

    constexpr Point topLeft() const { return {x, y}; }
    constexpr Size size() const { return {width, height}; }
    constexpr bool empty() const { return width <= 0.0f || height <= 0.0f; }

    constexpr bool contains(const Point& p) const {
        return p.x >= x && p.x < right() && p.y >= y && p.y < bottom();
    }

    constexpr Rect offset(float dx, float dy) const { return {x + dx, y + dy, width, height}; }

    constexpr Rect inset(const Insets& insets) const {
        // Parenthesized calls keep these safe if a platform header defines
        // the classic min/max macros.
        return {x + insets.left,
                y + insets.top,
                (std::max)(0.0f, width - insets.horizontal()),
                (std::max)(0.0f, height - insets.vertical())};
    }

    constexpr Rect intersect(const Rect& other) const {
        const float l = (std::max)(x, other.x);
        const float t = (std::max)(y, other.y);
        const float r = (std::min)(right(), other.right());
        const float b = (std::min)(bottom(), other.bottom());
        return {l, t, (std::max)(0.0f, r - l), (std::max)(0.0f, b - t)};
    }

    constexpr bool operator==(const Rect& other) const {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }

    constexpr bool operator!=(const Rect& other) const { return !(*this == other); }
};

}  // namespace crui
