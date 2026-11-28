# CruelUI-Lite 布局系统完整文档

本文档描述 CruelUI-Lite 当前的布局模型、自动尺寸、滚动容器、实际页面组织方式和常见问题。

适用版本：VS2026 / v145 工具集，C++17。

---

## 1. 设计目标

CruelUI-Lite 的布局系统不是完整的 CSS Flexbox，也不是约束求解器。

目标：

- 可预测
- 同步
- 代码量小
- 容易组合
- 通过 `StackLayout` / `GridLayout` / `FlowLayout` 覆盖大部分桌面 UI
- 通过自动尺寸减少手写像素
- 保留手动 `setBounds()` 的能力

非目标：

- 完整的 CSS 约束模型
- 自动测量任意控件内容
- 多轴约束求解
- 动画布局
- 响应式断点
- 双向文本排版

---

## 2. 坐标与几何

### 2.1 单位

所有布局坐标和尺寸使用 **DIP**，即与 DPI 无关的逻辑像素。

不要把 Win32 的物理像素和 DIP 混用。窗口层会处理 DPI 转换。

### 2.2 bounds

每个 `Widget` 有一个 `Rect bounds_`：

```cpp
struct Rect {
    float x;
    float y;
    float width;
    float height;
};
```

`bounds` 是**相对父控件**的矩形。

```cpp
child->x();
child->y();
child->width();
child->height();
child->bounds();
```

父控件绘制子控件时：

```cpp
painter.translate(child->bounds().x, child->bounds().y);
```

命中测试时：

```cpp
childPoint = parentPoint - child->bounds().position;
```

### 2.3 contentRect

`Widget::contentRect()` 是布局真正占用的区域：

```cpp
virtual Rect contentRect() const {
    return {0, 0, width(), height()};
}
```

普通控件就是自身完整区域。

`Window` 会覆盖它，排除标题栏：

```cpp
Rect Window::contentRect() const {
    return {0, titleBarHeight, width(), height() - titleBarHeight};
}
```

所以：

```text
Window
├── 标题栏 44
└── contentRect
    └── 根布局
```

### 2.4 坐标换算

```cpp
Point windowPoint = widget->mapToWindow(localPoint);
Point localPoint  = widget->mapFromWindow(windowPoint);
```

自定义控件、Popup、Tooltip 和拖拽逻辑通常需要这两者。

---

## 3. Widget 树与布局生命周期

### 3.1 父子关系

```cpp
auto* panel = parent->addChild<Panel>();
```

父控件通过 `unique_ptr` 拥有子控件。

删除：

```cpp
parent->removeChild(panel);
// 或
parent->clearChildren();
```

不要手动 `delete` `addChild()` 返回的指针。

### 3.2 addChild 与 layout.add 是两件事

`addChild()` 只建立父子关系和生命周期，不会自动加入布局。

必须显式：

```cpp
auto* child = panel->addChild<Panel>();
layout->add(*child);
```

如果忘记 `layout->add()`：

- 控件仍然在树里
- 仍然参与绘制和命中测试
- 但 layout 不会给它分配 bounds
- 它可能停留在 `(0,0)` 或上一次手动 bounds

### 3.3 布局触发

以下操作会触发布局：

```cpp
setLayout()
layout->add()
layout->remove()
layout->setSpacing()
layout->setMargin()
layout->setDirection()
layout->setCrossAlign()
setPreferredSize()
setAutoSize()
setMinSize()
setMaxSize()
setBounds()
setVisible()
removeChild()
```

`Widget::updateGeometry()` 会把变化通知父控件并重新布局。

### 3.4 布局是同步的

```text
Widget::setBounds()
    ↓
onResize()
    ↓
relayout()
    ↓
Layout::apply(parent, contentRect())
    ↓
children->setBounds()
    ↓
children->relayout()
```

没有独立的异步 layout queue。

---

## 4. 布局批量构建

大量创建控件时，可以暂停布局：

```cpp
panel->setLayoutSuspended(true);

for (const auto& item : items) {
    auto* row = panel->addChild<Panel>();
    row->setPreferredSize({1.0f, 32.0f});
    layout->add(*row);
}

panel->resumeLayout();
```

行为：

- 暂停期间只记录 `layoutPending_`
- `resumeLayout()` 执行一次 relayout
- 避免每个 `add` / `setPreferredSize` 都触发布局

注意：

- 这是批量布局优化，不是全局异步布局系统
- 暂停期间子控件 bounds 可能仍是旧值
- 不建议在暂停期间依赖已经计算好的 bounds

### 4.1 延迟布局

`Window` 还提供可选的绘制前布局：

```cpp
window.setDeferredLayout(true);
```

开启后：

```text
setPreferredSize / setVisible / add/remove
→ window.requestLayout()
→ 下一次 paintClient 前统一 relayout()
```

默认关闭，保持同步行为。开启时会在 `paintClient` 中排空布局请求（最多 8 次），避免自动尺寸在布局过程中再次请求而漏掉。

### 4.2 sizeHint 缓存

`Widget::sizeHint()` 会缓存自动布局的 `measure()` 结果。以下操作会让当前控件及祖先缓存失效：

- `setPreferredSize`
- `setAutoSize`
- `setMinSize` / `setMaxSize`
- `setLayout`
- `setBounds`
- 子控件几何变化
- `layout->add/remove`
- spacing / margin / direction / column weights 变化

如果只想手动刷新：

```cpp
widget.invalidateSizeHint();
```

### 4.3 局部更新区域

```cpp
widget.invalidate(rect); // rect 使用 widget 本地坐标
```

会映射到窗口坐标并调用原生 `InvalidateRect`。

当前状态：

- 已建立局部更新区域
- `Window::paintClient` 会按 dirty 矩形裁剪 Painter
- `D2DPainter` 在第一帧之后只清除/绘制 dirty 区域
- 控件树遍历仍然是整树，后续可做脏矩形合并和子树跳过


---

## 5. sizeHint

### 5.1 preferredSize

默认：

```cpp
Size Widget::sizeHint() const {
    return preferredSize_;
}
```

常用：

```cpp
widget->setPreferredSize({200.0f, 32.0f});
```

`Widget` 默认 preferredSize 为：

```text
120 × 32
```

### 5.2 自动测量

```cpp
virtual Size sizeHint() const;
```

自动尺寸开启后：

```text
preferredSize
    ↓
layout->measure()
    ↓
min/max clamp
    ↓
最终 sizeHint
```

对应逻辑：

```cpp
Size Widget::sizeHint() const {
    Size hint = preferredSize_;

    if (layout_ && (autoWidth_ || autoHeight_)) {
        Size measured = layout_->measure(*this);
        if (autoWidth_) hint.width = measured.width;
        if (autoHeight_) hint.height = measured.height;
    }

    hint.width  = clamp(hint.width,  minSize_.width,  maxSize_.width);
    hint.height = clamp(hint.height, minSize_.height, maxSize_.height);
    return hint;
}
```

### 5.3 API

```cpp
widget->setAutoSize(false, true); // 宽固定，高自动
widget->setAutoWidth(true);
widget->setAutoHeight(true);

widget->setMinSize({320.0f, 120.0f});
widget->setMaxSize({720.0f, 420.0f});
```

规则：

- `autoWidth / autoHeight` 默认关闭
- 设置 min/max 时会保证 `min <= max`
- 自动尺寸依赖子控件已有合理的 `sizeHint()`

### 5.4 Label 自动测量

`Label` 额外支持文本测量：

```cpp
auto* label = panel->addChild<Label>("自动测量的文本", 14.0f, 400);
label->setAutoSize(true, true);
```

行为：

- `autoWidth`：按 `Window::measureText()` 结果测量
- `autoHeight`：按文本行高
- 支持换行时，按可用宽度估算行数
- 无窗口测量上下文时使用字体近似值

当前换行高度是近似值，不是完整的字形级排版。

---

## 6. StackLayout

### 6.1 创建

```cpp
auto* layout = panel->setLayout<StackLayout>(
    StackLayout::Direction::Vertical,
    10.0f,
    Insets{20.0f, 16.0f, 20.0f, 16.0f});
```

参数：

```text
direction
spacing
margin
```

### 6.2 添加子项

```cpp
layout->add(*header);       // stretch = 0，固定
layout->add(*content, 1.0f); // stretch = 1，占据剩余空间
layout->add(*footer);
```

### 6.3 apply 算法

```text
inner = content.inset(margin)
availableMain = inner.height 或 inner.width

visible = 所有 parent 匹配且 visible 的 item

fixed = sum(visible, stretch == 0 的 sizeHint 主轴尺寸)
spacingTotal = spacing * (visibleCount - 1)
flexible = max(0, availableMain - fixed - spacingTotal)
```

固定项：

```text
extent = sizeHint 主轴尺寸
```

弹性项：

```text
extent = flexible * item.stretch / totalStretch
```

### 6.4 交叉轴

垂直 Stack：

```text
child.width  = inner.width
child.height = extent
```

水平 Stack：

```text
child.width  = extent
child.height = inner.height
```

### 6.5 交叉轴对齐

```cpp
layout->setCrossAlign(StackLayout::CrossAlign::Center);
```

可选：

```cpp
Stretch  // 默认
Start
Center
End
```

垂直 Stack 中，非 Stretch 对齐会：

- 宽度取 `min(inner.width, sizeHint.width)`
- 按 Start / Center / End 调整 x

水平 Stack 中，调整 y 和 height。

### 6.6 measure

垂直：

```text
height = sum(child.sizeHint().height)
       + spacing * (count - 1)
       + margin.vertical()

width  = max(child.sizeHint().width)
       + margin.horizontal()
```

水平方向对称。

stretch 子项在 measure 中贡献自己的 sizeHint，而不是零。

### 6.7 自动高度卡片

```cpp
auto* card = page->addChild<Panel>();
card->setAutoHeight(true);

auto* layout = card->setLayout<StackLayout>(
    StackLayout::Direction::Vertical,
    10.0f,
    Insets{20.0f});

auto* title = card->addChild<Label>("标题", 16.0f, 650);
title->setPreferredSize({240.0f, 24.0f});
layout->add(*title);

auto* body = card->addChild<Label>("正文", 12.0f, 400);
body->setPreferredSize({240.0f, 40.0f});
layout->add(*body);
```

卡片高度自动为：

```text
20 + 24 + 10 + 40 + 20 = 114
```

### 6.8 注意事项

- stretch 项在父容器自动测量时仍贡献 hint
- 自动高度的父容器中包含 stretch spacer 时，可能需要 `setMinSize()`
- 空间不足时固定项会溢出，flexible 变为 0
- 默认不会自动裁剪溢出内容

---

## 7. FlowLayout

### 7.1 用途

水平标签、筛选器、卡片流、工具栏按钮。

```cpp
auto* flow = panel->setLayout<FlowLayout>(
    8.0f,
    Insets{16.0f});

for (auto* chip : chips) {
    flow->add(*chip);
}
```

### 7.2 行为

- 按水平方向排列
- 超出可用宽度时换行
- 每行高度取该行最高子项
- 不支持 stretch 分配
- 子项尺寸使用 sizeHint

### 7.3 measure

`measure()` 使用父控件当前宽度作为可用宽度：

```text
available = parent.width() - margin.horizontal()
```

如果父控件宽度尚未确定，可能按单行计算，最终布局时再换行。

### 7.4 注意事项

- 适合小控件，不适合等高网格
- 没有行间距独立参数，行间距使用 spacing
- 没有垂直流式布局

---

## 8. GridLayout

### 8.1 创建

```cpp
auto* grid = form->setLayout<GridLayout>(
    2,
    9.0f,
    Insets{12.0f});
```

### 8.2 添加

```cpp
grid->add(*label, 0, 0);
grid->add(*input, 0, 1);
grid->add(*fullWidth, 1, 0, 1, 2);
```

签名：

```cpp
add(widget, row, column, rowSpan = 1, columnSpan = 1);
```

### 8.3 列宽

默认等宽：

```text
columnWidth =
    (inner.width - spacing * (columnCount - 1)) / columnCount
```

### 8.4 列宽比例

```cpp
grid->setColumnStretch({1.0f, 3.0f});
```

效果：

```text
column0 : column1 = 1 : 3
```

权重为 0 时该列宽度为 0，通常应保证至少有一个正权重。

### 8.5 行高

单行项：

```text
rowHeight[row] = max(
    rowHeight[row],
    widget.sizeHint().height
)
```

跨行项：

```text
如果跨行总高度 < widget.sizeHint().height
    → 差值加到最后一行的行高
```

### 8.6 子项尺寸

```text
width = sum(columnWidths[col..col+span])
      + spacing * (columnSpan - 1)

height = sum(rowHeights[row..row+span])
       + spacing * (rowSpan - 1)
```

### 8.7 自动测量

`GridLayout::measure()`：

- 行数 = 最大 row + rowSpan
- 列数 = 最大 column + columnSpan
- 列宽按子项 hint 分摊
- 行高按 hint 汇总
- 包含 margin / spacing

`apply()` 使用实际列宽/权重，`measure()` 使用内容估算，两者在自动宽度下可能不是完全相同的分配策略。

### 8.8 示例

```cpp
auto* form = scroll->setContent<Panel>();
form->setAutoHeight(true);

auto* grid = form->setLayout<GridLayout>(
    2, 10.0f, Insets{16.0f});
grid->setColumnStretch({1.0f, 3.0f});

grid->add(*nameLabel, 0, 0);
grid->add(*nameInput, 0, 1);
grid->add(*emailLabel, 1, 0);
grid->add(*emailInput, 1, 1);
```

---

## 9. ScrollView

### 9.1 不是 Layout

`ScrollView` 是普通 `Widget` 容器，不是 `Layout`。

它内部：

1. 计算 content 高度
2. 给 content 设置 bounds
3. 通过 `-scrollY` 偏移内容
4. 显示右侧滚动条

### 9.2 使用

```cpp
auto* scroll = page->addChild<ScrollView>();
scroll->setPreferredSize({1.0f, 1.0f});
pageLayout->add(*scroll, 1.0f);

auto* content = scroll->setContent<Panel>();
content->setAutoHeight(true);
content->setLayout<StackLayout>(
    StackLayout::Direction::Vertical,
    16.0f,
    Insets{0.0f});
```

### 9.3 内容高度

```cpp
contentHeight =
    max(content_->sizeHint().height,
        content_->height())
```

或者：

```cpp
scroll->setContentHeight(720.0f);
```

### 9.4 溢出

当：

```text
contentHeight > viewportHeight
```

显示垂直滚动条。

内容宽度会减去滚动条占位。

### 9.5 边界

- 只有垂直滚动
- content 内部布局仍按完整内容高度执行
- 水平滚动需要内部控件自己处理
- 滚动条是独立子控件
- 只有视觉偏移，不改变 content 自身坐标

### 9.6 主题设计器示例

```cpp
auto* scroll = page.addChild<ScrollView>();
scroll->setPreferredSize({1.0f, 1.0f});
pageLayout->add(*scroll, 1.0f);

auto* content = scroll->setContent<Panel>();
content->setAutoHeight(true);
auto* contentLayout = content->setLayout<StackLayout>(
    StackLayout::Direction::Vertical, 16.0f);
```

---

## 10. Window 与 App

### 10.1 Window

```cpp
auto* root = window.setLayout<StackLayout>(
    StackLayout::Direction::Horizontal,
    16.0f,
    Insets{20.0f});
```

根布局使用 `contentRect()`，不会占用标题栏。

### 10.2 App

[app.cpp](../src/app.cpp) 默认：

```cpp
window.setTitleBarHeight(48.0f);
window.setLayout<StackLayout>(
    StackLayout::Direction::Vertical,
    14.0f,
    Insets{28.0f});
```

所以：

```text
标题栏 48
+
上下边距 28
+
控件间距 14
```

---

## 11. Gallery 实际结构

### 11.1 根布局

```text
Window
└── StackLayout(Horizontal, gap 16, margin 20)
    ├── Sidebar  stretch 0
    └── Content  stretch 1
```

### 11.2 侧栏

```text
StackLayout(Vertical, gap 5)
├── 品牌
├── 折叠按钮
├── 分组标题
├── Navigation ×4
└── footer
```

### 11.3 页面

```text
Page
└── StackLayout(Vertical, gap 14)
    ├── header
    ├── demo card
    └── code card
```

### 11.4 主题设计器

```text
Page
└── ScrollView
    └── auto-height content
        └── StackLayout(Vertical, gap 16)
            ├── editor / preview row
            └── code card
```

主题设计器使用自动内容高度和 ScrollView，避免固定窗口下内容拥挤。

---

## 12. 常见组合模式

### 12.1 固定侧栏 + 弹性内容

```cpp
auto* root = window.setLayout<StackLayout>(
    StackLayout::Direction::Horizontal,
    16.0f,
    Insets{20.0f});

root->add(*sidebar, 0.0f);
root->add(*content, 1.0f);
```

### 12.2 页面卡片

```cpp
auto* pageLayout = page->setLayout<StackLayout>(
    StackLayout::Direction::Vertical,
    14.0f);

auto* card = page->addChild<Panel>();
card->setAutoHeight(true);
pageLayout->add(*card);
```

### 12.3 自动高度表单

```cpp
auto* form = scroll->setContent<Panel>();
form->setAutoHeight(true);

auto* grid = form->setLayout<GridLayout>(
    2, 9.0f, Insets{12.0f});
```

### 12.4 流式标签

```cpp
auto* flow = panel->setLayout<FlowLayout>(
    8.0f, Insets{12.0f});

for (auto* tag : tags) {
    flow->add(*tag);
}
```

### 12.5 批量构建

```cpp
panel->setLayoutSuspended(true);

for (...) {
    auto* row = panel->addChild<Panel>();
    layout->add(*row);
}

panel->resumeLayout();
```

---

## 13. 常见错误

### 13.1 忘记 layout.add

```cpp
auto* child = parent->addChild<Panel>();
// 缺少 layout->add(*child)
```

结果：控件可能停留在 `(0,0)`。

### 13.2 自动高度的子项没有 sizeHint

```cpp
auto* card = page->addChild<Panel>();
card->setAutoHeight(true);
// 没有 layout，也没有 preferredSize
```

结果：高度可能退化为默认值或 0。

### 13.3 自动容器包含 stretch spacer

```cpp
card->setAutoHeight(true);
layout->add(*spacer, 1.0f);
```

measure 时 spacer 使用自己的 hint，通常只有 1 像素。

需要时：

```cpp
card->setMinSize({0.0f, 120.0f});
```

### 13.4 Grid 列宽权重全为 0

```cpp
grid->setColumnStretch({0.0f, 0.0f});
```

结果所有列宽度为 0。

### 13.5 在 measure / onPaint 中修改布局

不要在 `sizeHint()`、`measure()` 或 `onPaint()` 内调用：

```cpp
setBounds()
setPreferredSize()
layout->add()
```

这可能触发递归布局或不断重绘。

### 13.6 误以为 ScrollView 支持水平滚动

当前只有垂直滚动。水平溢出由内部控件处理。

### 13.7 误以为 setVisible(false) 删除布局项

隐藏项仍保留在 layout 的 item 列表中：

- 不参与 apply
- 不参与 measure
- 重新显示后恢复

---

## 14. API 速查

### Widget

```cpp
void setPreferredSize(Size);
void setAutoSize(bool width = true, bool height = true);
void setAutoWidth(bool);
void setAutoHeight(bool);
void setMinSize(Size);
void setMaxSize(Size);

void setLayoutSuspended(bool);
void resumeLayout();
void invalidate(const Rect& localRect);

Size sizeHint() const;
Rect contentRect() const;
```

### StackLayout

```cpp
StackLayout(Direction, spacing, Insets);

void add(Widget&, float stretch = 0);
void remove(Widget&);
void clear();

void setDirection(Direction);
void setSpacing(float);
void setMargin(Insets);
void setCrossAlign(CrossAlign);
```

### FlowLayout

```cpp
FlowLayout(spacing, Insets);

void add(Widget&);
void remove(Widget&);
void clear();

void setSpacing(float);
void setMargin(Insets);
```

### GridLayout

```cpp
GridLayout(columns, spacing, Insets);

void add(Widget&, row, column,
         rowSpan = 1, columnSpan = 1);

void setColumns(int);
void setColumnStretch(std::vector<float>);
void setSpacing(float);
void setMargin(Insets);
```

### ScrollView

```cpp
void setContent(std::unique_ptr<Widget>);
void setContentHeight(float);
void setScrollY(float);
float contentHeight() const;
bool scrollbarVisible() const;
```

---

## 15. 当前边界

仍然不支持：

- CSS Flexbox 完整语义
- 自动换行文本的精确字形高度
- 基线对齐
- 自动行高（Label 例外，需开启 auto）
- 自动列宽（只能等宽或权重）
- 完整的异步全局 layout queue（已有可选绘制前布局）
- 多脏矩形合并与子树跳过（已有单区域裁剪）
- 布局动画
- 双向文本
- 自动裁剪溢出内容

已有能力：

- 单轴 Stack
- 水平 Flow
- 等宽/权重 Grid
- 自动宽高
- min/max
- 交叉轴对齐
- Label 文本测量
- 垂直 ScrollView
- 批量布局 suspend/resume

---

## 16. 相关文件

- [include/crui/layout.h](../include/crui/layout.h)
- [src/layout.cpp](../src/layout.cpp)
- [src/grid_layout.cpp](../src/grid_layout.cpp)
- [include/crui/widget.h](../include/crui/widget.h)
- [src/widget.cpp](../src/widget.cpp)
- [include/crui/widgets/label.h](../include/crui/widgets/label.h)
- [src/widgets/label.cpp](../src/widgets/label.cpp)
- [src/widgets/scroll_view.cpp](../src/widgets/scroll_view.cpp)
- [src/window.cpp](../src/window.cpp)
- [src/app.cpp](../src/app.cpp)
- [examples/gallery/main.cpp](../examples/gallery/main.cpp)

---

## 17. 结论

推荐的心智模型：

```text
StackLayout  = 单轴堆叠 + stretch + margin + spacing + cross align
FlowLayout   = 水平流式换行
GridLayout   = 等宽或权重列 + 行高 hint + row/column span
ScrollView   = 垂直视口 + 内容偏移 + 自动滚动条
measure()    = 可选的自然尺寸
autoSize     = 让容器根据 measure 自动决定宽高
suspend      = 批量构建时合并布局
```

如果只需要记住三件事：

1. `addChild()` 之后还要 `layout->add()`
2. 卡片需要自动高度时使用 `setAutoHeight(true)`
3. 内容超出页面时使用 `ScrollView`，并让 content 自动高度
