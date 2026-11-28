# RadioButton 用法

`RadioButton` 是同一父控件、同一 group id 内互斥的单选按钮。

## 最简写法（App 门面）

```cpp
return crui::run("Radio Demo", 520, 360, [](crui::App& app) {
    app.title("选择密度");

    auto& compact = app.radio("紧凑", 1);
    auto& comfortable = app.radio("舒适", 1, true);
    auto& spacious = app.radio("宽松", 1);

    auto& result = app.text("当前：舒适");

    comfortable.toggled.connect([&result](bool checked) {
        if (checked) {
            result.setText("当前：舒适");
        }
    });
});
```

App 会把控件都加到同一个 `Window` 下，所以相同 group id 会自动互斥。

## 手动创建并排成一行

```cpp
// 1. 窗口自己的根布局，用来摆放这一行
auto* root = window.setLayout<crui::StackLayout>(
    crui::StackLayout::Direction::Vertical, 12.0f, crui::Insets{24.0f});

// 2. 创建一个透明容器，作为三个 radio 的直接父控件
auto* row = window.addChild<crui::Panel>();
row->setPreferredSize({420.0f, 32.0f});

// 3. 给这个容器设置横向布局：间距 8 DIP，无额外 margin
auto* rowLayout = row->setLayout<crui::StackLayout>(
    crui::StackLayout::Direction::Horizontal, 8.0f);

// 4. 把 row 交给窗口根布局；否则 row 不会自动获得位置和大小
root->add(*row);

// 5. 创建 radio 并加入 row 的布局
auto* compact = row->addChild<crui::RadioButton>("紧凑", 1, false);
auto* comfortable = row->addChild<crui::RadioButton>("舒适", 1, true);
auto* spacious = row->addChild<crui::RadioButton>("宽松", 1, false);

for (crui::RadioButton* radio : {compact, comfortable, spacious}) {
    radio->setPreferredSize({130.0f, 28.0f});
    rowLayout->add(*radio);
}
```

`Panel` 是它们的直接父控件；布局只负责摆放，不改变分组关系。`addChild` 只建立父子关系，**不会自动把控件加入布局**，所以每层都要显式 `layout->add()`。

## 分组规则

构造：

```cpp
RadioButton(std::string text, int group = 0, bool checked = false);
```

互斥条件：

1. 两个 `RadioButton` 必须有**同一个直接父控件**；
2. 两个按钮的 `group()` 必须相同。

```cpp
auto* a = panel->addChild<crui::RadioButton>("A", 1);
auto* b = panel->addChild<crui::RadioButton>("B", 1);   // 与 A 互斥
auto* c = panel->addChild<crui::RadioButton>("C", 2);   // 独立组

auto* otherPanel = window.addChild<crui::Panel>();
auto* d = otherPanel->addChild<crui::RadioButton>("D", 1); // 不与 A 互斥
```

最后一行很关键：`d` 虽然 group 也是 1，但父控件不同，所以不会影响 `a`。

## 读取当前选中项

没有独立的 ButtonGroup 对象。保存指针并监听 `toggled`：

```cpp
crui::RadioButton* selected = comfortable;

for (crui::RadioButton* radio : {compact, comfortable, spacious}) {
    radio->toggled.connect([&selected, radio](bool checked) {
        if (checked) {
            selected = radio;
        }
    });
}
```

也可以直接查询：

```cpp
if (comfortable.checked()) {
    // ...
}
```

## 程序化切换

```cpp
comfortable.setChecked(true);   // 自动取消同组其他按钮
comfortable.setChecked(false);  // 允许整组没有选中项
```

注意：

- 点击已经选中的按钮不会取消它，这是单选按钮的常规行为。
- `setChecked(false)` 可以主动清空选择。
- 构造时 `checked=true` 不会触发 `toggled`；只有运行时调用 `setChecked()` 才会。
- 同组多个按钮都在构造时传 `checked=true` 不会自动互斥，因为构造时还没有父控件。只给一个按钮传 `true`，或添加后再 `setChecked(true)`。

## 信号

```cpp
radio.toggled.connect([](bool checked) {
    // 被选中时 true；因同组其他按钮被选中而取消时 false
});
```

切换顺序通常是：

1. 旧按钮取消选中，发出 `toggled(false)`
2. 新按钮选中，发出 `toggled(true)`

## 键盘和焦点

- `RadioButton` 默认 `FocusPolicy::StrongFocus`，可以通过 Tab 到达。
- 聚焦后按 Space 选中。
- 当前实现不支持方向键在组内移动；如果需要键盘方向键，可在外层拦截并手动 `setChecked()`。
- 焦点环绘制在控件内部，不会超出 bounds。

## 样式

```cpp
crui::RadioButtonStyle style;
style.circleBackground = crui::Color::hex(0x0A111E);
style.circleBorder = crui::Color::hex(0x34465F);
style.checkedBackground = crui::Color::hex(0x5B8CFF);
style.dot = crui::Color::hex(0xB9D0FF);
style.textColor = crui::Color::hex(0xCDDAEE);
style.font.size = 12.0f;
style.ringWidth = 1.5f;

radio.setStyle(style);
radio.setPreferredSize({140.0f, 28.0f});
```

选中/取消有 0.16 秒过渡动画。

## 常见问题

### 不同面板里的按钮没有互斥

检查直接父控件是否相同。布局嵌套、滚动容器、不同 Panel 都会切断分组。

### 点击后整组消失

检查是否调用了 `setChecked(false)`；普通点击不会清空。

### 初始状态有两个选中

构造时多个 `checked=true` 不会互斥。只保留一个初始选中，或添加后再切换。

### 键盘方向键不工作

当前只实现了 Space 选择；方向键需要应用自己处理。
