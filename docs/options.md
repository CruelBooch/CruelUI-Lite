# Crui 可选项

Crui 的默认路径是“一个窗口 + 单列布局 + 常用控件”。下面列出可以按需启用的选项、对应 API 和默认值；没有列出的能力默认不启用。

## 1. 入口方式

| 方式 | API | 说明 |
| --- | --- | --- |
| 全自动 | `crui::run(title, width, height, build)` | 自动创建 `Application`、`Window`、显示并进入消息循环 |
| 手动 Window | `Application` → `Window` → `crui::run(window, build)` | 自己持有 `Application` 和 `Window`，`App` 只借用窗口 |
| 手动 App | `App app(window); app.run();` | 自己控制构建和启动时机 |

`Application` 必须先于 `Window` 创建。

## 2. App 门面默认值

| 项 | 默认 |
| --- | --- |
| 背景 | `0x0E1526` |
| 标题栏 | 深色，48 DIP |
| 布局 | 单列 `StackLayout`，间距 14，边距 28 |
| 最小尺寸 | 创建时的宽高 |
| 控件样式 | 深色输入框、蓝色强调色 |

`App` 快捷方法：

```cpp
app.title(...);      app.text(...);       app.label(...);
app.button(...);     app.input(...);      app.textArea(...);
app.checkBox(...);   app.toggle(...);     app.slider(...);
app.progress(...);   app.radio(...);
app.window();        app.layout();        app.add<T>(...);
app.close();         app.run();
```

## 3. Window 选项

`WindowOptions` 是构造参数：

| 字段 | 默认 | 说明 |
| --- | --- | --- |
| `minimizeButton` | `true` | 是否显示最小化按钮 |
| `maximizeButton` | `true` | 是否显示最大化按钮 |
| `closeButton` | `true` | 是否显示关闭按钮 |
| `sizeLocked` | `false` | 锁定窗口大小；最大化按钮临时隐藏 |
| `icon` | `0` | 0 表示使用 exe 图标资源 ID 1；也可传 HICON 数值 |

```cpp
crui::WindowOptions options;
options.minimizeButton = false;
options.maximizeButton = false;
crui::Window window(640, 480, "无最小化/最大化", options);
```

锁定窗口大小：

```cpp
crui::WindowOptions options;
options.sizeLocked = true;
crui::Window window(640, 480, "固定尺寸", options);

// 运行时切换
window.setSizeLocked(true);
window.setSizeLocked(false);
```

锁定时：

- 原生左右/下 resize frame 不再返回 resize 命中
- 最大化按钮临时隐藏，并从 `HTMAXBUTTON` / Snap Layouts 命中中移除
- 系统菜单的“大小”和“最大化”禁用
- 保留原生窗口边框和 DWM 阴影
- `SetWindowPos` 等程序化 API 仍可改变大小，锁定针对用户交互

| API | 默认 | 说明 |
| --- | --- | --- |
| `setBackground(Color)` | `0xF4F6FB` | 客户区背景 |
| `captionButtonVisible()` | 按 options | 查询按钮是否启用 |
| `setCaptionButtonVisible()` | — | 运行时显示/隐藏单个按钮 |
| `titleBarRect()` | — | 标题栏矩形 |
| `captionButtonRect()` | — | 用户自绘按钮时使用的命中矩形 |
| `setTitleBarPainter()` | 空 | 完全接管标题栏绘制；不再画默认图标/标题/按钮 |
| `clearTitleBarPainter()` | — | 恢复默认标题栏 |
| `setCaptionButtonHandler()` | 空 | 手动绑定按钮动作；设置后替换默认最小化/最大化/关闭 |
| `captionButtonClicked` | — | 按钮点击信号，默认动作存在时也会发出 |
| `setIcon()` | exe 图标 | 设置自定义 HICON |
| `setTitleBarHeight(float)` | `48` | 自绘标题栏高度 |
| `setTitleBarStyle(TitleBarStyle)` | 自动明暗 | 标题栏完整配色和字体 |
| `setDarkTitleBar(bool)` | `false` | 只影响 DWM frame/border，自定义标题栏仍走自动样式 |
| `setBackdropMaterial(BackdropMaterial)` | `None` | `None` / `Acrylic` / `Mica` / `MicaAlt` |
| `setMinimumSize(Size)` | `360×240` | 最小客户区 |
| `setSizeLocked(bool)` | `false` | 禁止交互式缩放/最大化，保留原生边框和 DWM 阴影 |
| `sizeLocked()` | — | 查询锁定状态 |
| `setCloseToTray(bool)` | `false` | 关闭按钮隐藏到托盘 |
| `show()` / `hide()` | — | 显示/隐藏 |
| `minimize()` / `toggleMaximize()` | — | 最小化/最大化切换 |
| `setTitle(std::string)` | 构造参数 | 修改标题 |
| `closed` | — | 窗口关闭信号 |
| `setClipboardText()` / `clipboardText()` | — | UTF-8 剪贴板 |
| `updateImePosition()` | — | 手动刷新 IME 位置 |

标题栏样式可覆盖：背景、顶边、边框、文字、非激活文字、图标底色/文字、按钮 hover/pressed、关闭按钮 hover/pressed/glyph、标题字体、图标字体、按钮宽度。

窗口材质：

```cpp
closeCheck->toggled.connect([&window](bool on) {
    window.setCaptionButtonVisible(crui::CaptionButton::Close, on);
});
trayCheck->toggled.connect([&window](bool on) {
    window.setCloseToTray(on);
});

window.setBackdropMaterial(crui::BackdropMaterial::Acrylic);
window.setBackdropMaterial(crui::BackdropMaterial::Mica);
window.setBackdropMaterial(crui::BackdropMaterial::MicaAlt);
window.setBackdropMaterial(crui::BackdropMaterial::None);
```

- 使用 DWM 系统背景 + DirectComposition 透明客户区
- 需要让页面/容器背景带透明度，系统材质才能透出
- Windows 11 使用 `DWMWA_SYSTEMBACKDROP_TYPE`
- Windows 10 回退到 Acrylic 合成属性
- 不支持时自动保留原有不透明背景

自定义标题栏和手动按钮绑定：

```cpp
window.setTitleBarPainter([](crui::Painter& painter, const crui::Rect& bar) {
    painter.fillRect(bar, crui::Color::hex(0x223344));
    // 图标、标题、按钮全部由用户绘制
});

window.captionButtonClicked.connect([](crui::CaptionButton button) {
    // 最小化 / 最大化 / 关闭
});

window.setCaptionButtonHandler([](crui::CaptionButton button) {
    // 设置后替换默认动作
});
```

自绘标题栏时，默认按钮不再绘制；用 `window.captionButtonRect(CaptionButton::Close)` 等拿到命中矩形自行绘制。默认图标取自 exe 资源 ID 1，资源缺失时回退系统应用图标。

## 4. Widget 选项

| API | 默认 | 说明 |
| --- | --- | --- |
| `setVisible(bool)` | `true` | 隐藏项不参与布局、不命中 |
| `setEnabled(bool)` | `true` | 禁用后不接收输入 |
| `setFocusable(bool)` | `true` | 是否参与点击聚焦和 Tab |
| `setFocusPolicy(FocusPolicy)` | `None` | `None` / `ClickFocus` / `TabFocus` / `StrongFocus` |
| `setShowFocusRing(bool)` | `true` | 保留焦点但隐藏该控件的焦点装饰 |
| `setHitTestEnabled(bool)` | `true` | 关闭后仍绘制但跳过命中测试，适合动画 overlay |
| `setDragTransparent(bool)` | Label/Panel 为 true | 无标题栏窗口中把该区域当作拖动标题栏 |
| `setFocusRingsEnabled(bool)` | `true` | 进程级焦点环开关；不改变键盘焦点 |
| `setClipToBounds(bool)` | `true` | 关闭后可用于阴影、徽标、浮层 |
| `raise()` / `lower()` | — | 同层 z-order |
| `setPreferredSize(Size)` | `120×32` | 布局尺寸提示 |
| `setAutoSize(bool,bool)` | `false,false` | 宽/高由布局 measure 自动推导 |
| `setMinSize(Size)` / `setMaxSize(Size)` | 无限制 | 自动尺寸上下限 |
| `setCursor(Cursor)` | `Default` | `Arrow` / `Hand` / `IBeam` / `SizeHorizontal` / `SizeVertical` / `Cross` |
| `setName(std::string)` | 空 | 调试/查找用名称 |
| `setTooltip(std::string)` | 空 | 鼠标悬停时自动显示 Tooltip |
| `setLayout<T>(...)` | 无 | 自定义布局 |
| `setLayoutSuspended(bool)` | `false` | 暂停布局，`resumeLayout()` 统一重排 |
| `invalidate(Rect)` | — | 局部更新区域，D2D 绘制按区域裁剪 |
| `requestAnimation()` | — | 启动按需动画帧线程 |

## 5. 布局选项

`StackLayout`：

- 方向：`Vertical` / `Horizontal`
- `spacing`
- 四边 `Insets` margin
- 每个子项独立 `stretch`
- 固定尺寸使用 `setPreferredSize()`
- 自动尺寸使用 `setAutoSize()` / `setAutoHeight()`；`StackLayout::measure()` 汇总子项 hint、spacing 和 margin
- 自动尺寸结果受 `setMinSize()` / `setMaxSize()` 约束
- `setCrossAlign()`：Stretch / Start / Center / End
- `FlowLayout`：水平排列并自动换行
- `GridLayout::setColumnStretch({1,3})`：列宽比例
- `setLayoutSuspended(true)` / `resumeLayout()`：批量构建时只重排一次
- `Window::setDeferredLayout(true)`：绘制前统一布局
- `Widget::invalidate(Rect)`：建立局部原生更新区域并按区域裁剪 D2D 绘制
- Label 的 `setAutoSize()` 会按文本测量宽高

子控件也可以完全手动 `setBounds()`，不挂布局。

### 5.1 GridLayout

`GridLayout` 使用等宽列，行高由该行控件的 `sizeHint()` 决定：

```cpp
auto* grid = form->setLayout<crui::GridLayout>(
    2, 9.0f, crui::Insets{12.0f});

grid->add(*label, 0, 0);
grid->add(*input, 0, 1);
grid->add(*fullWidth, 1, 0, 1, 2); // rowSpan, columnSpan
```

### 5.2 ScrollView

```cpp
auto* scroll = panel->addChild<crui::ScrollView>();
auto* content = scroll->setContent<crui::Panel>();
content->setPreferredSize({700.0f, 520.0f});
scroll->setContentHeight(520.0f); // 可选；默认读 content sizeHint
```

- 垂直滚动
- 滚轮、滚动条拖动
- PageUp / PageDown / Home / End
- 内容高度变化通过 `onChildGeometryChanged` 自动刷新
- 当前没有水平滚动条

### 5.3 Popup

`Popup` 是 Window 内部的 overlay，不创建新的 HWND。它必须是 Window 的直接子控件。

```cpp
auto* popup = window.addChild<crui::Popup>();
popup->setBackground(crui::Color::hex(0x0D1626));
popup->setBounds({100.0f, 100.0f, 260.0f, 180.0f});
popup->open({100.0f, 100.0f, 260.0f, 180.0f});
```

- 默认点击外部关闭
- Escape 由 Window 统一关闭
- `setCloseOnOutsideClick(false)` 可用于模态层
- `closed` 信号
- 当前同一时刻只有一个活动 Popup

### 5.4 ComboBox

```cpp
auto* combo = panel->addChild<crui::ComboBox>();
combo->setItems({"紧凑", "舒适", "宽松"});
combo->setCurrentIndex(1, false);
combo->selectionChanged.connect([](int index) {
    // 选中项
});
```

支持鼠标、Space/Enter、Up/Down、Home/End；下拉层基于 `Popup`。

### 5.5 MessageDialog

异步消息对话框，默认使用窗口内 Popup：

```cpp
crui::MessageDialogOptions options;
options.buttons = crui::DialogButtons::OkCancel;
options.independentWindow = true; // 独立原生窗口
options.modal = true;             // 禁用父窗口，关闭后恢复
options.blur = true;              // 独立窗口 Acrylic；窗口内为半透明兜底
crui::MessageDialog::show(
    window,
    "确认",
    "继续执行？",
    options,
    [](crui::DialogResult result) {
        // Ok / Cancel / Yes / No
    });
```

- `independentWindow=false`：窗口内 Popup overlay，天然模态
- `independentWindow=true`：独立无标题栏小窗，内容直接铺在 Window 客户区；原生 system menu 被移除，只保留右上角一个自定义关闭按钮
- 独立窗口默认 400×190；`setTitleBarHeight(0)`，没有单独绘制的标题栏
- 无标题栏窗口启用 `setClientDragEnabled(true)`；无控件区域和 Label/Panel 空白区域会返回 `HTCAPTION`，可直接拖动，不绘制额外拖拽提示
- 按钮、关闭按钮等交互控件保持 `HTCLIENT`
- `modal=true`：独立窗口打开时禁用父窗口，关闭或确定后恢复
- `modal=false`：父窗口保持可交互
- `blur=true`：
  - 独立窗口整面使用 DWM Acrylic，并用主题色半透明 tint 保证文字对比
  - 窗口内使用半透明 scrim/card 兜底，DWM 不能只模糊子区域
- 独立窗口右上角关闭按钮回调 `Cancel`；按钮回调只触发一次
- 关闭的独立窗口会延迟到下一次 `show()` 前回收，避免在 `closed` 信号中销毁自身

### 5.6 MenuBar / Separator / SpinBox

```cpp
auto* menu = panel->addChild<crui::MenuBar>();
menu->addMenu("文件", {
    {"新建", [] {}},
    {"", {}, true},
    {"退出", [] {}},
});

auto* separator = panel->addChild<crui::Separator>();
separator->setPreferredSize({320.0f, 1.0f});

auto* spin = panel->addChild<crui::SpinBox>(3, 0, 10, 1);
spin->valueChanged.connect([](int value) {});
```

- `MenuBar`：水平菜单标题 + Popup 下拉项，支持 separator / enabled / checked
- `Separator`：水平或垂直
- `SpinBox`：范围、步进、鼠标上下按钮、滚轮、Up/Down、数字直接键入、`valueChanged(int)`

### 5.7 Toast / Tooltip

```cpp
crui::Toast::show(window, "保存成功", 2.4f, crui::ToastKind::Success);
crui::Toast::hide(window);
// ToastKind: Info / Success / Warning / Error

crui::Tooltip::show(window, "说明文字", {120.0f, 180.0f}, 3.5f);
crui::Tooltip::follow(window, {140.0f, 200.0f}); // 手动让可见 tooltip 跟随
crui::Tooltip::hide(window);
```

- 都是 Window 直接子控件，不占用活动 Popup
- Toast 固定在窗口右下角，最多 3 条堆叠，带类型图标、标题、消息、关闭按钮和右侧环形剩余时间
- 默认样式不再绘制左侧竖线，保持与其他卡片一致
- Toast 默认 2.4 秒后自动隐藏，进场/让位/退场都有位移动画
- 新的 Toast 从底部滑入；旧 Toast 自动上移；超时或关闭时向右滑出
- 自绘接口：

```cpp
crui::ToastOptions options;
options.kind = crui::ToastKind::Info;
options.customPainter =
    [](crui::Painter& painter, const crui::Rect& bounds,
       crui::ToastKind kind, float progress) {
        // 默认背景已绘制；这里替换默认图标/进度条装饰。
    };
crui::Toast::show(window, "自定义提示", options);
```
- Tooltip 默认 3.5 秒后自动隐藏；`duration <= 0` 时持续到 `hide()`
- Tooltip 在鼠标点击时自动隐藏，位置自动避让窗口边缘
- Tooltip 宽度按文本测量自适应，高度 28 DIP，无左侧装饰条
- Tooltip 不参与命中测试，鼠标穿过它时不会让 Window 把 tooltip 自己设为 hover 目标
- Tooltip 可见时跟随鼠标移动；靠近窗口边缘会自动翻到另一侧并保持 8 DIP 边距
- `Widget::setTooltip()` 的自动 Tooltip 和手动 `Tooltip::show()` 都会跟随
- `Widget::setTooltip("...")` 后，Window 在 hover 变化时自动显示/隐藏
- 适合做轻量状态提示；多条 Toast 队列尚未实现

### 5.8 ColorPicker / DatePicker / Image

```cpp
auto* color = panel->addChild<crui::ColorPicker>(crui::Color::hex(0x5B8CFF));
color->setRgb({255, 128, 0, 1.0f});
color->setHsv({32.0f, 1.0f, 1.0f, 1.0f});
color->setHsl({32.0f, 1.0f, 0.5f, 1.0f});
color->setHex("#FF8000");
color->setAlpha(0.8f);

auto rgb = color->rgb();
auto hsv = color->hsv();
auto hsl = color->hsl();

auto* date = panel->addChild<crui::DatePicker>(
    crui::CalendarDate{2026, 11, 27});
date->dateChanged.connect([](crui::CalendarDate date) {});

auto* image = panel->addChild<crui::Image>("assets/logo.png");
```

- ColorPicker：Chrome 风格 SV 色域、Hue 滑条、Alpha 滑条、HEX 输入、预设色板
- 颜色模式通过独立 API 提供：`setRgb` / `setHsv` / `setHsl` / `setHex` / `setAlpha`，不在 UI 里列 Tab
- HEX 支持 `#RGB` / `#RGBA` / `#RRGGBB` / `#RRGGBBAA`
- 选色器内显示白底/黑底 WCAG 对比度，以及 AA / AAA / 未通过提示
- DatePicker：月历网格、上/下月、今天、选中日高亮；日期自动按月份天数钳制
- Image：WIC 解码 PNG/JPEG/ICO；支持 `ImageFit::Stretch / Contain / Cover`，默认 Contain 并居中；缺失/损坏文件不绘制

### 5.9 Navigation

```cpp
auto* nav = panel->addChild<crui::Navigation>(
    crui::NavigationOrientation::Vertical);
nav->setEntries({
    {"概览", "\uE80F"},
    {"按钮", "\uE7C3"},
});
nav->selectionChanged.connect([](int index) {});
nav->setCollapsed(false);

crui::NavigationStyle style;
style.indicator = crui::Color::hex(0x5B8CFF);
style.itemHeight = 38.0f;
style.spacing = 7.0f;
style.iconFont.family = "Segoe MDL2 Assets";
style.collapsedWidth = 56.0f;
// Horizontal 导航默认自带圆角 track；可用 trackBackground /
// trackBorder / trackPadding / trackCornerRadius 覆盖。
nav->setStyle(style);
```

- `Vertical` / `Horizontal`
- 水平导航默认在 `Navigation` 内部绘制圆角 track：`trackBackground`、`trackBorder`、`trackPadding`、`trackCornerRadius`；这是库内建行为，不需要在 Gallery 单独加容器
- 如需关闭 track，将两个 track 颜色设为 `Color::transparent()` 并把 `trackPadding` 设为 0
- 自绘条目，不创建子 Button
- `NavigationItem` 支持 UTF-8 文本和 iconfont glyph
- `setCollapsed()` 折叠为 icon rail；折叠宽度由 `collapsedWidth` 控制
- Gallery 侧栏顶部也提供了“折叠”按钮，折叠时宽度以 0.24 秒动画从 240 变为 72
- 折叠时保持导航条目的原有垂直位置，只淡出标题/说明文字
- 圆角选中指示器在条目之间平滑滑动
- 指示器时长根据旧/新条目距离自适应：近距离快，远距离变慢
- 支持 Hover、键盘方向键、Home/End、焦点环
- 点击/程序设置 `setSelectedIndex` 都会触发指示器动画
- 指示器使用 `EaseOutBackSoft`，只轻微越过目标再回弹
- 鼠标点击不显示焦点框；键盘焦点框带 0.12 秒淡入淡出，并跟随指示器当前位置

### 5.10 Theme / ThemeRipple

```cpp
crui::Theme::setMode(crui::ThemeMode::Light);
const crui::ThemeColors& c = crui::Theme::colors();

const crui::Rect button = window.captionButtonRect(crui::CaptionButton::Theme);
crui::ThemeRipple::play(window,
                        {button.x + button.width / 2, button.y + button.height / 2},
                        crui::ThemeMode::Light);
```

- `ThemeMode::Dark` / `ThemeMode::Light`
- `Theme::colors()` 提供 window/sidebar/surface/border/text/textMuted/accent 等 token
- `Theme::setAccent()` 可编程设置 accent；Gallery 的“主题设计器”页面可编辑全部 `ThemeColors` 并生成代码
- `Theme::setColors(const ThemeColors&)` 应用完整自定义调色板；`Theme::clearCustomColors()` 恢复模式默认值
- `Theme::setColors()` 会通知已订阅窗口自动刷新
- `Theme::setShape(const ThemeShape&)` 可设置 cardRadius / controlRadius / smallRadius / borderWidth / titleBarHeight
- `ThemeShape` 已应用于 Panel / Button / TextInput / ComboBox / SpinBox / DatePicker / ColorPicker / CheckBox / ScrollView / Navigation / MenuBar；显式圆形按钮不会被压扁
- `Theme::hasCustomShape()` 判断当前是否启用了全局形状覆盖
- Gallery 代码卡提供“复制”按钮，复制完整代码片段到剪贴板
- 现有控件不需要重建；`D2DPainter` 在画笔层把深色 token 映射到亮色 token
- 自绘用户颜色时可用 `painter.setThemeColorMapping(false)` 临时关闭映射
- 亮色模式应同时调用 `window.setDarkTitleBar(false)`；`ThemeRipple` 已处理
- `ThemeRipple::play()` 先保存旧帧，再从标题栏主题按钮位置圆形揭示新主题；深→亮为白圆，亮→深为黑圆
- 标题栏主题按钮为 `CaptionButton::Theme`，可用 `setCaptionButtonVisible` 关闭
- 过渡进行中的新请求会直接重定向当前圆形：目标回到旧主题时圆收缩，目标再次前进时圆继续扩散；不会等待整段动画结束，也不会叠加旧帧
- 到达目标后 overlay 保留 0.65 秒 grace 窗口：期间的点击继续重定向当前圆形，不会被忽略，也不会新建过渡；grace 结束后才真正收尾
- 主题圆形 overlay 使用 `setHitTestEnabled(false)`，不会阻塞按钮点击、hover 或导航

大面积控件复用圆形揭示：

```cpp
crui::RippleReveal::play(
    *scrollView, {scrollView->width() / 2, scrollView->height() / 2},
    [scrollView] {
        // 在这里更新内容、颜色或重建局部子树
    });
```

- `RippleReveal` 会先保存旧窗口帧，调用一次 `apply`，再用圆形揭示新内容
- `apply` 只在旧帧准备好后调用一次
- 回调应尽量只改变目标控件；圆外区域依赖旧帧与新帧的差异
- 泛型揭示和主题揭示互斥，避免同一帧捕获彼此的半成品
- 如需运行时切换后立即重绘，调用 `window.invalidate()`

### 5.10.1 TextEdit 滚动与选区

```cpp
notes->setWordWrap(false);          // 关闭自动换行，出现水平滚动条
notes->setSubmitOnEnter(true);      // Enter 提交，Shift+Enter 换行
```

- 内容高度超出时自动显示右侧垂直滚动条
- `wordWrap=false` 且行宽超出时显示底部水平滚动条
- 滚动条支持拖动 thumb、点击轨道、滚轮；悬停时 thumb 高亮
- 滚动条上显示 Arrow 指针，文本区域保持 IBeam
- 右键点在已选区内时保留选区，复制/剪切仍作用于原选区；点在选区外才移动光标并清除选区
- Shift+滚轮水平滚动
- 多行选区按行高精确绘制，不上下重叠
- `TextInputStyle::showFrame=false` 可关闭输入框自己的边框/背景框

## 6. 文本输入选项

| 控件 | 选项 |
| --- | --- |
| `TextBox` | 单行、placeholder、只读、IME、剪贴板、Enter/点击外部 `submitted` |
| `TextEdit` | 多行、自动换行、垂直/水平滚动条、选区、placeholder、只读、`setSubmitOnEnter`、`setWordWrap` |
| `PasswordBox` | 密码掩码、选中/光标对齐、禁止复制/剪切 |

右键菜单：

```cpp
textInput->setContextMenuItems({
    {"复制", [](crui::TextInput& input) { input.copySelection(); }},
    {"", {}, true},
    {"全选", [](crui::TextInput& input) { input.selectAll(); }},
});
textInput->resetContextMenuItems();
```

通用：

- `setPlaceholder(std::string)`
- `setReadOnly(bool)`，默认 `false`
- `setStyle(TextInputStyle)`
- `selectAll()` / `select(begin, end)` / `setCaretIndex()`
- `text()` / `setText()`；程序化 `setText()` 会清空撤销/重做历史
- `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` 撤销/重做，连续输入 800ms 内合并为一步
- `canUndo()` / `canRedo()` / `undo()` / `redo()`
- `textChanged` 信号

默认字体 14 DIP，字体族为 `Microsoft YaHei UI`，避免汉字后接空格时 DirectWrite 在 CJK/拉丁 fallback 之间切换度量。选中高亮默认比行高多 2 DIP。

`TextInputStyle` 可覆盖：背景、边框、焦点边框、文字、placeholder、选区、光标、字体、padding、圆角、行高、`selectionExtraHeight`。

## 7. 控件样式选项

| 控件 | 可选项 |
| --- | --- |
| `Button` | 背景、hover、pressed、文字色、边框、圆角、字体 |
| `CheckBox` | 框背景/边框、选中色、勾色、文字色、字体、圆角 |
| `RadioButton` | 圆背景/边框、选中背景、圆点色、文字色、字体、环宽、分组；详见 [radio.md](radio.md) |
| `ToggleSwitch` | 轨道关/开颜色、滑块色、文字色、字体、轨道宽高 |
| `Slider` | 轨道、填充、滑块、滑块边框、轨道高度、滑块半径 |
| `ProgressBar` | 轨道、填充、轨道高度；只有确定进度，没有 indeterminate |
| `Label` | 字号、字重、颜色、对齐、换行、文本 |

## 8. 动画选项

```cpp
crui::Animation animation;
animation.start(from, to, duration, easing);
animation.start(to, duration, easing);
```

- 缓动：`Linear`、`EaseOutCubic`、`EaseInOutCubic`、`EaseOutQuint`、`EaseInOutQuart`、`EaseOutBack`、`EaseOutBackSoft`、`EaseOutElastic`
- `snapTo()` / `stop()` / `tick(dt)` / `running()` / `value()`
- 自定义控件重写 `onAnimationFrame(dt)` 并调用 `requestAnimation()`
- 内置动画：Button、CheckBox、RadioButton、ToggleSwitch、ProgressBar、TextInput 焦点、ScrollView、Popup、MessageDialog
- 全局开关：

```cpp
crui::setAnimationsEnabled(false); // true 恢复
bool enabled = crui::animationsEnabled();
```

关闭后新动画直接 snap，运行中的动画在下一次 tick 完成，状态仍然立即生效。

帧调度不是可配置项：动画期间由宿主动画线程循环 `DwmFlush()`，按显示器合成节奏向 UI 线程投递帧；结束后线程停止。DirectComposition 使用 `Present(0)`，避免和 `DwmFlush()` 双重等待 vsync。

## 9. 托盘选项

| API | 说明 |
| --- | --- |
| `TrayIcon(window)` | 绑定一个窗口 |
| `show()` / `hide()` / `visible()` | 图标显示状态 |
| `setTooltip(std::string)` | 悬停提示 |
| `setIconFile(std::string)` | 自定义图标文件 |
| `setMenu(vector<TrayMenuItem>)` | 右键菜单 |

`TrayMenuItem` 支持：`label`、`onClick`、`separator`、`checked`、`enabled`。

`Window::setCloseToTray(true)` 可让关闭按钮只隐藏窗口；托盘菜单调用 `Window::close()` 才会真正退出。

## 10. 构建选项

- MSBuild：`Debug|x64`、`Release|x64`
- 静态库：`cruelui`
- 示例：`cruelui_demo`、`cruelui_hello`
- 测试：`cruelui_tests`
- 输出：`out\Debug\`、`out\Release\`
- 中间文件：`out\obj\`

## 11. 当前没有做成可选项的能力

- 多脏矩形合并与子树跳过（已有单区域裁剪）
- 时间轴、关键帧、弹簧动画
- 不确定进度条
- 多页面路由/导航组件
- 全局主题切换
- 可替换字体管理
- 多渲染后端运行时切换（当前编译期使用 D2D）
