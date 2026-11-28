#pragma once

#include <vector>

#include "crui/geometry.h"

namespace crui {

class Widget;

class Layout {
public:
    virtual ~Layout() = default;

    // The parent calls this with its local content rectangle whenever its
    // geometry changes. Implementations position child widgets.
    virtual void apply(Widget& parent, const Rect& content) = 0;
    // Natural size for auto-sized widgets. Layouts should include margins,
    // spacing, and visible children; stretch items contribute their hint.
    virtual Size measure(const Widget& parent) const {
        (void)parent;
        return {};
    }
    virtual void onChildRemoved(Widget& child) { (void)child; }
};

// A compact single-axis layout. Items with stretch == 0 use their sizeHint;
// remaining space is shared by items with stretch > 0. This is enough for
// cards, toolbars and settings panels without a full constraint solver.
class StackLayout final : public Layout {
public:
    enum class Direction { Vertical, Horizontal };
    enum class CrossAlign { Stretch, Start, Center, End };

    explicit StackLayout(Direction direction = Direction::Vertical,
                         float spacing = 8.0f,
                         Insets margin = Insets{});

    void add(Widget& widget, float stretch = 0.0f);
    void remove(Widget& widget);
    void clear();

    void setDirection(Direction direction);
    Direction direction() const { return direction_; }

    void setSpacing(float spacing);
    float spacing() const { return spacing_; }

    void setMargin(Insets margin);
    Insets margin() const { return margin_; }

    void setCrossAlign(CrossAlign align);
    CrossAlign crossAlign() const { return crossAlign_; }

    void apply(Widget& parent, const Rect& content) override;
    Size measure(const Widget& parent) const override;
    void onChildRemoved(Widget& child) override;

private:
    struct Item {
        Widget* widget = nullptr;
        float stretch = 0.0f;
    };

    Widget* host_ = nullptr;
    Direction direction_;
    float spacing_;
    Insets margin_;
    CrossAlign crossAlign_ = CrossAlign::Stretch;
    std::vector<Item> items_;
};

// Equal-width column grid. Rows are sized from their widgets' sizeHint heights.
class GridLayout final : public Layout {
public:
    explicit GridLayout(int columns = 2,
                        float spacing = 8.0f,
                        Insets margin = Insets{});

    void add(Widget& widget,
             int row,
             int column,
             int rowSpan = 1,
             int columnSpan = 1);
    void remove(Widget& widget);
    void clear();

    int columns() const { return columns_; }
    void setColumns(int columns);
    // 可选列权重：{1,3} 表示第二列是第一列的三倍；空向量表示等宽。
    // Optional column weights; empty means equal widths.
    void setColumnStretch(std::vector<float> stretch);
    const std::vector<float>& columnStretch() const { return columnStretch_; }
    float spacing() const { return spacing_; }
    void setSpacing(float spacing);
    Insets margin() const { return margin_; }
    void setMargin(Insets margin);

    void apply(Widget& parent, const Rect& content) override;
    Size measure(const Widget& parent) const override;
    void onChildRemoved(Widget& child) override;

private:
    struct Item {
        Widget* widget = nullptr;
        int row = 0;
        int column = 0;
        int rowSpan = 1;
        int columnSpan = 1;
    };

    int columns_ = 2;
    std::vector<float> columnStretch_;
    float spacing_ = 8.0f;
    Insets margin_;
    Widget* host_ = nullptr;
    std::vector<Item> items_;
};

// 水平流式布局：子项超出可用宽度时自动换行。
// Horizontal flow layout: wraps items to the next line when they overflow.
class FlowLayout final : public Layout {
public:
    explicit FlowLayout(float spacing = 8.0f, Insets margin = Insets{});

    void add(Widget& widget);
    void remove(Widget& widget);
    void clear();

    void setSpacing(float spacing);
    float spacing() const { return spacing_; }
    void setMargin(Insets margin);
    Insets margin() const { return margin_; }

    void apply(Widget& parent, const Rect& content) override;
    Size measure(const Widget& parent) const override;
    void onChildRemoved(Widget& child) override;

private:
    Widget* host_ = nullptr;
    float spacing_ = 8.0f;
    Insets margin_;
    std::vector<Widget*> items_;
};

}  // namespace crui
