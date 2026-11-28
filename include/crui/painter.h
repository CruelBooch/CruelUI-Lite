#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "crui/color.h"
#include "crui/geometry.h"

namespace crui {

struct Font {
    std::string family = "Segoe UI";
    float size = 14.0f;  // DIPs
    int weight = 400;    // 400 regular, 600 semibold, 700 bold
    bool italic = false;
};

enum class TextAlign { Left, Center, Right };
enum class TextVAlign { Top, Middle, Bottom };
enum class ImageFit { Stretch, Contain, Cover };

struct TextStyle {
    Font font;
    Color color = Color::black();
    TextAlign align = TextAlign::Left;
    TextVAlign valign = TextVAlign::Middle;
    bool wrap = false;
    bool ellipsis = false;
};

// The rendering contract seen by widgets. This is the seam that keeps the
// widget tree independent from Direct2D; a future backend only has to
// implement these calls.
class Painter {
public:
    virtual ~Painter() = default;

    virtual void save() = 0;
    virtual void restore() = 0;

    // Translation-only transform. Widgets are laid out in DIPs.
    virtual void translate(float dx, float dy) = 0;

    // Intersects the current clip with rect (in current local coordinates).
    // Returns false when the resulting clip is empty; the caller should skip
    // drawing. Clips pushed after a save() are removed by the matching
    // restore().
    virtual bool clipRect(const Rect& rect) = 0;

    virtual void fillRect(const Rect& rect, const Color& color) = 0;
    virtual void fillRoundRect(const Rect& rect, float radius, const Color& color) = 0;
    virtual void strokeRoundRect(const Rect& rect,
                                 float radius,
                                 const Color& color,
                                 float width = 1.0f) = 0;
    virtual void fillCircle(const Point& center, float radius, const Color& color) = 0;
    virtual void strokeCircle(const Point& center,
                              float radius,
                              const Color& color,
                              float width = 1.0f) = 0;
    virtual void drawLine(const Point& from,
                          const Point& to,
                          const Color& color,
                          float width = 1.0f) = 0;

    // Linear gradient with normalized stops (0..1) along the rect.
    virtual void fillLinearGradient(
        const Rect& rect,
        const std::vector<std::pair<float, Color>>& stops,
        bool horizontal) = 0;

    virtual void drawText(std::string_view text, const Rect& box, const TextStyle& style) = 0;
    virtual Size measureText(std::string_view text, const Font& font) = 0;

    // Temporary escape hatch for user-authored colors (for example a color
    // picker swatch): disable the global dark/light palette mapping.
    virtual void setThemeColorMapping(bool enabled) { (void)enabled; }

    // Theme transition support. captureThemeSnapshot() copies the currently
    // painted frame; the transition overlay then draws that stale frame outside
    // an expanding circle while the new theme is painted underneath.
    virtual bool captureThemeSnapshot() { return false; }
    virtual bool hasThemeSnapshot() const { return false; }
    virtual void drawThemeSnapshotOutsideCircle(Point center, float radius) {
        (void)center;
        (void)radius;
    }

    // Opaque native icon handle (HICON on Win32). 0 means no icon.
    virtual void drawIcon(std::uintptr_t nativeIcon, const Rect& rect) = 0;

    // File-backed image (PNG/JPEG/ICO via WIC). Missing files draw nothing.
    virtual void drawImage(std::string_view path, const Rect& rect) = 0;

    virtual void drawImage(std::string_view path, const Rect& rect, ImageFit fit) {
        (void)fit;
        drawImage(path, rect);
    }
};

}  // namespace crui
