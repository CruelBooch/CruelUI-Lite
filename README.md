# CruelUI-Lite

一个刻意保持轻量的 **C++17 保留模式 GUI 框架**。当前实现使用 **Win32 + Direct2D / DirectWrite**，但公开头文件不包含任何 Windows 或 D2D 类型：控件树只依赖 `crui::Painter` 抽象，渲染内核与窗口宿主都可以替换。

![CruelUI Gallery](docs/screenshot.png)

`cruelui_gallery` 是 WinUI Gallery 风格的展示应用：左侧导航切换按钮、文本、选择、数值等页面，每个页面包含实时示例和代码片段。另有一个更短的 `cruelui_demo` 单窗口示例。

更完整的架构、事件流和移植说明见 [docs/architecture.md](docs/architecture.md)；全部可选 API 和默认值见 [docs/options.md](docs/options.md)。

## 设计目标

- **保留模式**：控件就是状态容器。文字、选中状态、滑块值、悬停/按下/焦点状态都保存在 `Widget` 对象里，事件直接修改对象，树本身负责下一次绘制。
- **类似 QWidget，但更小**：`Window` 本身就是控件树的根，可以直接 `window.addChild<Button>(...)`；父控件用 `std::unique_ptr` 持有子控件，API 返回稳定的裸指针。
- **渲染内核独立**：控件层只认识 `Painter` 的少量绘图/状态虚函数，Direct2D 代码全部在 `src/render/`。将来移植平台时不需要重写控件。
- **最轻量**：无第三方依赖，只静态链接 Windows 自带的 `d2d1`、`dwrite`、`dwmapi`、`imm32`、`shell32`、`winmm`、`user32`、`gdi32`。
- **完整窗口外壳**：原生 caption 被替换成 D2D 绘制的标题栏，但拖动、双击最大化、边缘缩放和系统菜单仍走 Win32 原生路径。
- **易用**：最短只需 `crui::run(...)` + `App` 快捷方法；也支持手动创建 `Window`，或继承 `Widget` 自绘控件。

## 特性

- 单一控件树，`Window` 是根 `Widget`，可多窗口。
- 鼠标按下/抬起/移动、进入/离开、滚轮、键盘、焦点、鼠标捕获。
- 点击聚焦、Tab / Shift+Tab 焦点遍历、Enter / Space 激活按钮；焦点可关闭，焦点装饰可单独隐藏。
- 控件默认按 bounds 裁切；`setClipToBounds(false)` 支持阴影/徽标/浮层，`raise/lower` 控制同层顺序。
- `StackLayout`：纵向/横向、间距、边距、固定尺寸、`stretch`、交叉轴对齐。
- `FlowLayout`：水平排列，超出宽度自动换行。
- `GridLayout`：等宽列或权重列、行列跨度。
- 自动尺寸：`setAutoSize()` / `setAutoHeight()` / `setMinSize()` / `setMaxSize()`。
- 批量布局：`setLayoutSuspended()` / `resumeLayout()`。
- `ScrollView`：垂直滚动、滚轮、滚动条拖动、PageUp/PageDown/Home/End、自动内容高度。
- `ComboBox`：Popup + 可选项列表，支持键盘、信号和自定义样式。
- `Popup`：窗口内 overlay，支持外部点击关闭、Escape、焦点和模态。
- `MessageDialog`：异步确认/警告对话框；可选窗口内 Popup 或 400×190 可拖动无标题栏小窗，支持模态和整窗 Acrylic 模糊，关闭按钮只有一个。
- Theme Designer：编辑全部 ThemeColors 与 ThemeShape，实时预览并生成可复制代码。
- 内置控件：`Panel`、`Label`、`Button`、`CheckBox`、`RadioButton`、`ToggleSwitch`、`Slider`、`ProgressBar`、`TextBox`、`TextEdit`、`PasswordBox`、`ComboBox`、`SpinBox`、`ColorPicker`、`DatePicker`、`ScrollView`、`MenuBar`、`Separator`、`Image`。
- 单行/多行文本输入：14 DIP 默认字号、CJK-first 字体、光标、选区、鼠标拖选、Shift+方向键、Home/End、Ctrl+A/C/X/V/Z/Y、撤销/重做、剪贴板、自动横向/纵向滚动、单词换行、IME 组合预览、只读模式、可自定义右键菜单。
- 系统托盘：`TrayIcon`、右键菜单、左键显示/隐藏、关闭到托盘、Explorer 重启后自动恢复图标。
- `Signal<Args...>` 轻量信号，`connect` 返回连接 id，可 `disconnect`。
- UTF-8 文本 API，DirectWrite 负责字体回退与排版。
- DIP 坐标；Per-Monitor DPI v2；高 DPI 下鼠标坐标自动换算。
- **D2D 自绘标题栏**：左侧默认绘制 exe 图标资源；标题、最小化/最大化/关闭按钮由同一套 `Painter` 绘制。`WindowOptions` 可隐藏任意按钮，`setTitleBarPainter()` 可完全自绘，`setCaptionButtonHandler()` 可手动绑定按钮动作。
- 标题栏样式可定制；不设置时按窗口背景自动推导明暗主题。
- 窗口尺寸可锁定：`WindowOptions::sizeLocked` / `setSizeLocked()` 禁止交互式缩放和最大化，保留原生边框与 DWM 阴影。
- 窗口材质：`setBackdropMaterial(BackdropMaterial::Acrylic / Mica / MicaAlt)`，客户区通过 DirectComposition 透明合成，支持 DWM 系统背景。
- 保留原生窗口拖动、双击最大化/还原、边缘缩放、系统菜单和 Windows 11 Snap Layouts；关闭/最小化/最大化按钮由框架自绘。
- 保留标准 DWM 窗口阴影和原生左右/下 resize frame；只把顶部 caption 扩展进客户区，不调用 `DwmExtendFrameIntoClientArea`。
- 逐窗口 D2D 双缓冲、无闪烁；已按原生更新区域裁剪绘制，控件树遍历仍整树。
- 轻量标量动画 `Animation` + 按需 DWM 合成帧线程；按钮 hover/press、复选框、单选框、开关、进度条、文本输入焦点、ScrollView 滚轮、Popup 展开和对话框入场默认有过渡。
- WinUI Gallery 风格展示应用：侧栏导航、示例卡片、实时控件和代码片段。
- 紧凑 demo：一个窗口、一个单列布局，只放必要控件，不堆叠展示面板。
- 最简接入只需一个 `crui::run(...)` 和几个 `App` 方法；复杂布局仍可直接使用 `Window`/`Widget`。

## 环境要求

- Windows 10 1703+ 或 Windows 11。
- Visual Studio 2026，安装 **Desktop development with C++**、MSVC **v145** 工具集和 Windows 10/11 SDK。
- 构建系统：Visual Studio 原生 **MSBuild** 工程，直接打开解决方案即可。

## 构建与运行

### Visual Studio

直接打开 [CruelUI-Lite.sln](CruelUI-Lite.sln)，选择 `Debug | x64` 或 `Release | x64`，然后 **Build Solution**。把 `cruelui_gallery` 设为启动项目后按 F5 即可运行 Gallery。

解决方案包含：

- `cruelui`：静态库
- `cruelui_gallery`：WinUI Gallery 风格展示
- `cruelui_demo`：紧凑单窗口示例
- `cruelui_hello`：最小示例
- `cruelui_tests`：无窗口核心测试

### 命令行

在 “Developer PowerShell for VS 2026” 中：

推荐使用构建脚本（串行构建静态库，失败时自动清理重试）：

```powershell
.\build.ps1 -Configuration Debug -Test
.\build.ps1 -Configuration Release -Test
```

脚本会生成：

```text
.\out\Debug\cruelui_gallery.exe
.\out\Debug\cruelui_demo.exe
.\out\Debug\cruelui_hello.exe
.\out\Debug\cruelui_tests.exe
```

也可以直接使用 MSBuild，但建议单进程构建：

```powershell
msbuild CruelUI-Lite.sln /m:1 /p:Configuration=Debug /p:Platform=x64
```

如果 `msbuild` 不在 PATH 中，可以使用 VS 安装目录下的 `MSBuild\Current\Bin\MSBuild.exe`。所有中间文件在 `out\obj\`，可执行文件在 `out\Debug\` / `out\Release\`。

为避免并行静态库构建偶发 `LNK1235`，推荐使用根目录脚本：

```powershell
.\build.ps1 -Configuration Debug -Test
.\build.ps1 -Configuration Release -Test
```

脚本先构建 `cruelui.lib`，再依次构建可执行项目，并在失败时清理静态库重试。

## Gallery

`cruelui_gallery` 是主要展示应用：

- 左侧导航按“开始 / 基础控件 / 布局与组件 / 窗口”四组组织
- 侧栏支持折叠为 72 DIP 的 icon rail，顶部“折叠”按钮切换，宽度带 0.24 秒动画
- 每个示例页包含实时演示卡片和代码卡片；代码区是只读多行 TextEdit，可选择并复制
- 概览页按分组列出全部示例入口，并显示每组示例数量
- 滚动与网格页展示 `ScrollView` + `GridLayout` 表单
- 弹出与组合页展示 `ComboBox` + `MessageDialog`
- 更多控件页展示 `MenuBar`、`PasswordBox`、`SpinBox`、`Separator`、Toast 和 Tooltip
- 颜色日期图像页展示 `ColorPicker`（SV/Hue/Alpha 可视化 + RGB/HSV/HSL/HEX API）、`DatePicker` 和 WIC 文件图片
- `Navigation` 库内建水平圆角 track；导航页展示水平/垂直导航、iconfont、折叠和滑动指示器
- 材质页展示 Acrylic/Mica/MicaAlt，并用复选框联动窗口最小化/最大化/关闭、尺寸锁定和关闭到托盘
- 主题设计器页可编辑全部 ThemeColors 以及圆角/边框/标题栏高度，实时预览并生成代码；每张代码卡右上角都有“复制”按钮
- 标题栏提供 sun/moon iconfont 主题按钮，点击以按钮位置为圆心扩散切换亮/暗主题；按钮可在材质页关闭
- 全部控件使用真实 CruelUI 控件、焦点、动画和输入法
- 窗口标题栏使用资源图标

## 紧凑 Demo

`cruelui_demo` 只保留一个 560×560 窗口：

- 一个输入框
- 一个通知开关
- 一个滑块，联动一条进度条
- 一个“应用”按钮
- 一个“隐藏到托盘”按钮

没有侧栏、页面栈、统计卡、渲染管线或额外的设置面板。托盘菜单只保留“显示 / 隐藏”和“退出”。

所有可选 API 和默认值见 **[docs/options.md](docs/options.md)**。

## 最小程序

```cpp
#include <windows.h>
#include <memory>
#include <string>
#include "crui/crui.h"

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    return crui::run("CruelUI Lite - 你好", 520, 300, [](crui::App& app) {
        app.title("你好，保留模式。");
        auto& status = app.text("点击次数：0");
        auto clicks = std::make_shared<int>(0);
        app.button("点我", [&status, clicks] {
            status.setText("点击次数：" + std::to_string(++*clicks));
        });
    });
}
```

`crui::run` 自动持有 `Application` 和 `Window`，`App` 默认提供深色主题、单列布局和常用控件快捷方法：

- `app.title()` / `app.text()` / `app.label()`
- `app.button()` / `app.input()` / `app.textArea()`
- `app.checkBox()` / `app.toggle()` / `app.slider()` / `app.progress()` / `app.radio()`

需要完全控制布局时，继续用 `app.window()`、`app.layout()` 或 `app.add<T>()`；底层 `Window`/`Widget` API 仍然可用。

`Window` 也可以手动创建；`Application` 必须先于 `Window` 构造，外部 `Window` 仍由调用方持有：

```cpp
int APIENTRY wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    crui::Application application;
    crui::Window window(520, 300, "CruelUI Lite");

    return crui::run(window, [](crui::App& app) {
        app.title("手动创建 Window");
        app.button("点我", [] {});
    });
}
```

也可以直接构造 `crui::App app(window);` 后调用 `app.run()`。`App` 只借用外部 `Window`，不会销毁它。

运行效果：

![Hello example](docs/hello.png)

生命周期约定：

1. `Application` 必须先于所有 `Window` 构造，并晚于所有 `Window` 析构。
2. `Window` / `Widget` 不可拷贝。控件由父控件拥有，**不要 delete `addChild` 返回的指针**。
3. 用 `removeChild()` 移除控件；用 `clearChildren()` 清空子树。
4. 回调里捕获控件指针时，要保证控件生命周期覆盖连接的生命周期。界面存活到 `exec()` 返回的常见写法是安全的。

## 目录结构

```text
CruelUI-Lite.sln      Visual Studio 解决方案
cruelui.vcxproj       静态库工程
cruelui_gallery.vcxproj WinUI Gallery 风格展示工程
cruelui_demo.vcxproj  紧凑 demo 工程
cruelui_hello.vcxproj 最小示例工程
cruelui_tests.vcxproj 测试工程
CruelUI.Common.props  共享编译/链接设置
build.ps1             串行、可重试的构建脚本
assets/crui.ico       默认窗口图标
resources/cruelui.rc  图标资源，编进 demo/hello
include/crui/
  app.h              最简入口 crui::run + 单列窗口门面 App
  application.h      Application 生命周期与消息循环
  window.h           Win32 窗口 + 控件树根 + 自绘标题栏
  widget.h           Widget 基类、树、事件回调
  layout.h           Layout 接口与 StackLayout
  painter.h          渲染抽象（唯一被控件依赖的绘图接口）
  geometry.h/color.h/event.h/signal.h
  tray.h             系统托盘图标与菜单
  widgets/           Panel / Label / Button / CheckBox / RadioButton /
                     ToggleSwitch / Slider / ProgressBar / TextBox / TextEdit
src/
  app.cpp             App 门面与 crui::run
  widget.cpp
  window.cpp         事件分发、焦点、捕获、命中测试、自绘标题栏
  layout.cpp
  application.cpp
  render/d2d_painter.*   Direct2D/DirectWrite 后端
  platform/win32_host.*  HWND、消息循环、DPI、鼠标键盘翻译
  platform/win32_tray.cpp  Shell_NotifyIcon + 托盘菜单
  widgets/
examples/gallery/     WinUI Gallery 风格展示（单文件）
  main.cpp            UI kit、分组注册表、外壳和 11 个页面 builder
examples/demo/        紧凑 demo + 托盘
examples/hello/       最小示例
tests/               无窗口的控件/布局/信号测试
docs/architecture.md  架构与移植说明
docs/layout.md        布局系统完整文档
docs/options.md       可选项、API 与默认值清单
docs/radio.md         RadioButton 分组、事件和样式用法
```

## 核心概念

### 控件树与坐标

- 所有坐标和尺寸都是 **DIP（device-independent pixel）**。
- `Window` 的构造尺寸表示**客户区**尺寸；原生左右/下边框在客户区之外。
- 子控件的 `bounds` 相对于父控件左上角；`Window` 的客户端左上角是 `(0, 0)`。
- `Window::contentRect()` 默认预留顶部 48 DIP 给自绘标题栏；布局只占用标题栏以下的区域。
- `mapToWindow()` / `mapFromWindow()` 做坐标换算。
- 绘制时，父控件裁剪到子控件矩形，再平移坐标系；子控件在 `onPaint` 中始终按 `(0, 0)..(width, height)` 绘制。

### 布局

完整布局文档见 **[docs/layout.md](docs/layout.md)**。

```cpp
auto* layout = panel->setLayout<crui::StackLayout>(
    crui::StackLayout::Direction::Vertical, 10.0f, crui::Insets{20.0f});

auto* title = panel->addChild<crui::Label>("Title", 20.0f, 700);
title->setPreferredSize({200.0f, 28.0f});
layout->add(*title);

auto* content = panel->addChild<crui::Panel>();
content->setPreferredSize({200.0f, 100.0f});
layout->add(*content, 1.0f);  // stretch 吃掉剩余空间
```

规则很简单：

- `stretch == 0`：主轴尺寸取 `sizeHint()`（默认是 `setPreferredSize()` 设置的值）。
- `stretch > 0`：主轴尺寸按比例分配“总空间 - 固定项 - 间距”后的剩余空间。
- 垂直布局中宽度拉满内容区；水平布局中高度拉满内容区。
- 隐藏的控件不参与布局，显示/隐藏会触发父布局重排。
- `StackLayout::add()`、`remove()`、`setSpacing()`、`setMargin()`、`setDirection()` 以及 `Widget::removeChild()` 都会自动触发重排。

### 自动尺寸

容器可以让布局自己计算 `sizeHint()`，减少手写像素值：

```cpp
auto* card = panel->addChild<crui::Panel>();
card->setAutoSize(false, true); // 宽度跟随父布局，高度由内容决定

auto* layout = card->setLayout<crui::StackLayout>(
    crui::StackLayout::Direction::Vertical, 10.0f, crui::Insets{20.0f});

auto* title = card->addChild<crui::Label>("Title", 16.0f, 650);
title->setPreferredSize({200.0f, 24.0f});
layout->add(*title);

auto* body = card->addChild<crui::Label>("Body", 12.0f, 400);
body->setPreferredSize({200.0f, 40.0f});
layout->add(*body);
```

规则：

- `setAutoSize(width, height)`：显式启用自动宽/高
- `setAutoHeight(true)`：高度取布局的 `measure()`
- `setAutoWidth(true)`：宽度取布局的 `measure()`
- `setMinSize()` / `setMaxSize()`：对自动尺寸结果做上下限约束
- `StackLayout`：自然尺寸 = 子项 sizeHint 之和 + spacing + margin
- `GridLayout`：自然尺寸按列宽和行高计算
- `FlowLayout`：水平流式布局，超出宽度自动换行
- `StackLayout::setCrossAlign()`：Stretch / Start / Center / End
- `GridLayout::setColumnStretch({1, 3})`：列宽比例
- `Widget::setLayoutSuspended(true)`：批量构建时暂停布局，`resumeLayout()` 只重排一次
- `ScrollView` 的 content 也可以自动高度，配合 `setAutoHeight(true)` 自动出现滚动条
- `Label` 启用 `setAutoSize()` 后按实际文本测量宽高
- `Window::setDeferredLayout(true)`：把几何变化合并到下一次绘制前统一布局
- `Widget::invalidate(Rect)`：按原生更新区域裁剪绘制；控件树遍历仍为整树

这套布局仍然是“可预测的线性/网格/流式布局”，但可以把大量固定高度和手工测量从页面代码中移除。

### 主题与涟漪

```cpp
crui::Theme::setMode(crui::ThemeMode::Light);
const crui::ThemeColors& palette = crui::Theme::colors();

// 通常在标题栏主题按钮中调用；origin 传按钮中心
const crui::Rect button = window.captionButtonRect(crui::CaptionButton::Theme);
crui::ThemeRipple::play(window,
                        {button.x + button.width / 2, button.y + button.height / 2},
                        crui::ThemeMode::Light);
```

- `ThemeMode::Dark` / `ThemeMode::Light`
- 完整自定义调色板：`Theme::setColors(const ThemeColors&)`；Gallery 的“主题设计器”页可直接生成这段代码
- `Theme::setColors()` 更新调色板并通知已订阅的窗口自动重绘
- `Theme::clearCustomColors()` 恢复当前模式的默认调色板
- `Theme::setShape(const ThemeShape&)` 设置 cardRadius / controlRadius / smallRadius / borderWidth / titleBarHeight
- `Theme::setShape()` 会通知窗口重绘，并应用标题栏高度
- Panel / Button / TextInput / ComboBox / SpinBox / DatePicker / ColorPicker / CheckBox / ScrollView / Navigation / MenuBar 已消费 ThemeShape；显式圆形按钮保持圆形
- 现有控件不需要重建：`D2DPainter` 在画笔层把 stock 深色调色板映射到当前调色板
- 切换时先抓取旧帧，再让新主题从标题栏主题按钮位置以圆形扩散；深→亮是白圆，亮→深是黑圆
- 圆形外部保留旧帧，圆形内部显示新主题
- 标题栏 sun/moon 按钮使用 `Segoe MDL2 Assets` iconfont，并可通过 `CaptionButton::Theme` 隐藏
- 快速连点直接重定向当前圆形：回到旧主题时圆收缩，再切到新主题时圆继续扩散，不等待整段动画结束，也不会叠加旧帧
- 到达目标后 overlay 继续保留 0.65 秒 grace 窗口；期间点击会继续重定向同一个圆，窗口结束后才真正收尾
- 圆形 overlay 不参与命中测试，主题过渡期间按钮、hover 和导航仍可正常交互

大面积控件也可以使用同一套圆形揭示：

```cpp
crui::RippleReveal::play(
    *card, {card->width() / 2, card->height() / 2},
    [card] { card->setBackground(newColor); });
```
- 亮色模式下自动关闭深色标题栏

### 事件与焦点

- 鼠标移动先做深度命中测试，维护 `hovered` 并发送 `onMouseEnter/Leave`。
- 鼠标按下从最深控件向父控件冒泡，返回 `true` 表示已处理，框架随后 `SetCapture` 到该控件。
- 鼠标抬起总是发给捕获控件；即使指针移出控件，`Button` 也只有在控件内抬起才触发 `clicked`。
- 点击会把焦点交给最近的 `ClickFocus`/`StrongFocus` 祖先。
- Tab 按树顺序遍历 `TabFocus`/`StrongFocus` 控件；当前示例中按钮、复选框、滑块和文本框都可 Tab 聚焦。
- 键盘事件先给焦点控件，再向父控件冒泡。
- 滚轮事件从指针下最深控件向父控件冒泡。

### 焦点与图层选项

焦点参与是显式可关闭的：

```cpp
button->setFocusable(false);     // 点击和 Tab 都不再聚焦
button->setShowFocusRing(false); // 仍可聚焦，但隐藏该控件的焦点装饰
crui::setFocusRingsEnabled(false); // 进程内全局关闭焦点环，键盘焦点不变
button->setFocusPolicy(crui::FocusPolicy::None); // 另一种关闭方式
```

`setFocusable(false)` 会立即清空当前焦点，并从 `focusNext()` 的 Tab 遍历中移除；`setShowFocusRing(false)` 只影响绘制，键盘操作仍然有效。内置控件的焦点环都绘制在自身 bounds 内，所以控件贴着容器左边、上边放置时也不会被父级裁切。

默认情况下，每个子控件会被裁切到自己的 bounds。需要绘制阴影、徽标、浮层或自定义图层时，可以关闭这个裁切：

```cpp
badge->setClipToBounds(false);
badge->raise();  // 移到父控件子列表末尾，画在更上层
```

`raise()` / `lower()` 修改同级控件的绘制和命中顺序；`setClipToBounds(false)` 只解除该控件自身的 bounds 裁切，父链上的裁切仍然生效。若一个容器里的子控件需要越过容器边界，容器自身也需要 `setClipToBounds(false)`。

### 动画

动画核心是一个轻量标量补间 `Animation`，由宿主的按需动画帧线程驱动。动画期间工作线程循环 `DwmFlush()` 等待显示器合成，再向 UI 线程投递一帧；DirectComposition 以 `Present(0)` 提交，不额外等待 vsync。结束后线程 join，自动恢复到空闲状态。

```cpp
crui::Animation fade;
fade.start(0.0f, 1.0f, 0.2f, crui::Easing::EaseOutQuint);

void onPaint(crui::Painter& painter) override {
    // 使用 fade.value() 插值颜色、位置或透明度。
}

bool onAnimationFrame(float dt) override {
    if (!fade.running()) {
        return false;
    }
    fade.tick(dt);
    return fade.running();
}
```

自定义控件在开始动画时调用 `requestAnimation()`。返回 `true` 表示还需要下一帧；所有控件都返回 `false` 后，`Window` 自动停掉定时器。

内置控件已经接入：

- `Button`：hover 和 press 背景颜色渐变
- `CheckBox`：勾选填充和勾号淡入
- `RadioButton`：选中圆环和圆点过渡
- `ToggleSwitch`：滑块和轨道颜色过渡
- `ProgressBar`：进度填充过渡
- `TextBox` / `TextEdit`：焦点边框颜色和宽度过渡
- `ScrollView`：滚轮/PageUp/PageDown 平滑滚动
- `Popup`：非模态弹出层短距离滑入
- `MessageDialog`：卡片短距离上滑入场

`Animation` 是标量补间，不包含时间轴、关键帧、弹簧或多属性编排；需要时可以在控件里组合多个 `Animation`。

### 全局关闭动画

```cpp
crui::setAnimationsEnabled(false);
bool enabled = crui::animationsEnabled();
```

关闭后：

- 新 `Animation::start()` 直接 snap 到目标值
- 正在运行的动画在下一次 tick 直接完成
- 控件状态仍然立即更新
- 不再启动新的动画帧定时器

适合“减少动态效果”设置或低性能环境。Gallery 的“数值控件”页有一个“启用全局动画”开关。

### 单行/多行文本输入

`TextBox` 是单行输入，`TextEdit` 是多行输入；两者共享 `TextInput` 的编辑、选区、剪贴板和绘制逻辑。

```cpp
auto* name = window.addChild<crui::TextBox>();
name->setPlaceholder("Project name");
name->setPreferredSize({240.0f, 34.0f});
layout->add(*name);

name->submitted.connect([name] {
    // Enter 只是提交，不会把换行写进单行文本。
    auto value = name->text();
});

auto* notes = window.addChild<crui::TextEdit>();
notes->setPlaceholder("Multi-line notes...");
notes->setPreferredSize({320.0f, 120.0f});
layout->add(*notes);
```

`TextBox` 和 `TextEdit` 的不同点：

- `TextBox` 遇到 Enter 发 `submitted`，新行/制表符会被规范成空格；长文本横向滚动。
- `TextEdit` 默认遇到 Enter 插入换行；`setSubmitOnEnter(true)` 后普通 Enter 发 `submitted`，Shift+Enter 插入换行。右键点击选中区域内部会保留选区。
- `TextEdit` 多行内容超出可视区域时自动显示垂直/水平滚动条；`setWordWrap(false)` 关闭自动换行并启用水平滚动；悬停 thumb 会高亮。
- `ChatComposer` 组合 TextEdit、附件按钮、权限/模型 ComboBox 和圆形发送按钮，Enter 或发送按钮提交。

两者都支持：

- 鼠标点击定位、拖选、Shift+点击扩展选区。
- `Shift+方向键`、`Shift+Home/End`、`Ctrl+A` 选区。
- `Backspace/Delete`、`Ctrl+Backspace/Delete` 删除单词。
- `Ctrl+Left/Right` 按单词移动，`Home/End` 行首行尾，`Ctrl+Home/End` 文档首尾。
- `Ctrl+C/X/V` 走系统剪贴板，UTF-8 API。
- `setReadOnly` 只读；仍可选择/复制。
- `textChanged(std::string)` 信号；`TextBox::submitted` 在 Enter 以及鼠标点击输入框外部且文本变化时发出；Tab 切换和窗口失活不会触发。
- 默认右键菜单：剪切 / 复制 / 粘贴 / 全选。

自定义右键菜单：

```cpp
notes->setContextMenuItems({
    {"复制", [](crui::TextInput& input) { input.copySelection(); }},
    {"", {}, true},
    {"插入时间", [](crui::TextInput& input) {
        input.setText(input.text() + "12:00");
    }},
});

// 恢复默认菜单
notes->resetContextMenuItems();
```

密码输入：

```cpp
auto* password = window.addChild<crui::PasswordBox>();
password->setPlaceholder("Password");
password->setPreferredSize({240.0f, 36.0f});
```

`PasswordBox` 用固定掩码字符计算宽度，因此光标、选区和点击定位仍然对齐；复制/剪切密码内容会被拒绝。
- `TextInputStyle` 控制字体、背景、边框、焦点色、占位符、选区、光标、内边距和圆角。
- `Window::measureText()` 暴露 DirectWrite 测量，供自定义控件复用。

`TextInput` 内部用 UTF-32 保存文本，公开 API 仍是 UTF-8；`caretIndex()` / `selectionBegin()` / `select()` 的索引是 **Unicode 码点索引**，不是字节下标。

Windows 宿主处理 `WM_IME_COMPOSITION`，组合串会在光标处预览，提交时插入最终文本。控件通过 `Widget::imeCaretRect()` 报告光标位置；宿主在光标移动、滚动、窗口移动/缩放、DPI 变化和 IME 开始组合时，把 DIP 光标矩形换算成客户区物理像素，更新 `COMPOSITIONFORM` / `CANDIDATEFORM`，让 IME 组合窗和候选窗跟随输入位置。候选窗本身仍由系统 IME 绘制。

### 其他控件

除已有的 `CheckBox` / `Slider` / `Button` 外，新增：

- `RadioButton`：按父控件 + `group` 分组，选中一个会自动取消同组其他项；支持鼠标、Space、焦点环。
- `ToggleSwitch`：开关式布尔控件，`toggled(bool)` 信号。
- `ProgressBar`：0..1 进度条，`valueChanged(float)` 信号。
- 三者都支持独立 `Style`、禁用态和 D2D 圆角绘制。

```cpp
auto* card = window.addChild<crui::Panel>();
layout->add(*card);
auto* cardLayout = card->setLayout<crui::StackLayout>(
    crui::StackLayout::Direction::Vertical, 10.0f, crui::Insets{20.0f});

auto* radio = card->addChild<crui::RadioButton>("Comfortable", 1, true);
cardLayout->add(*radio);
radio->toggled.connect([](bool checked) {
    // checked == true 表示这一项被选中。
});

auto* toggle = card->addChild<crui::ToggleSwitch>("Notifications", true);
cardLayout->add(*toggle);
toggle->toggled.connect([](bool checked) {
    // ...
});

auto* progress = card->addChild<crui::ProgressBar>(0.42f);
cardLayout->add(*progress);
progress->setValue(0.75f);
```

完整展示在 `cruelui_demo` 的 Live state 卡片中。

### 系统托盘

系统托盘由 `TrayIcon` 管理。它使用一个隐藏的原生消息窗口接收 `Shell_NotifyIcon` 回调，不占用主窗口的客户区。

```cpp
crui::TrayIcon tray(window);
tray.setTooltip("CruelUI Lite");
tray.setMenu({
    {"Show / Hide", [&window] {
         if (window.isVisible()) {
             window.hide();
         } else {
             window.show();
         }
     }},
    {"", {}, true},  // separator
    {"Exit", [&window] { window.close(); }},
});

const bool trayReady = tray.show();
window.setCloseToTray(trayReady);
```

行为：

- 左键单击托盘图标切换窗口显示/隐藏；双击显示。
- 右键弹出原生菜单；分隔符、勾选状态和禁用项都支持。
- `Window::setCloseToTray(true)` 后，标题栏关闭按钮只隐藏窗口；`Window::close()` 仍然真正退出。
- Explorer 重启后会重新添加图标。
- 默认使用系统应用图标；`TrayIcon::setIconFile("app.ico")` 可换成自定义图标。

生命周期：`TrayIcon` 必须比它引用的 `Window` 晚构造、早析构。示例中先声明 `Window`，再声明 `TrayIcon`，因此 `exec()` 返回后托盘先清理，再销毁窗口。

### 自绘标题栏

窗口使用 `WS_THICKFRAME | WS_SYSMENU | WS_MAXIMIZEBOX | WS_MINIMIZEBOX`，但**不包含 `WS_CAPTION`**。`WM_NCCALCSIZE` 只把顶部 caption 区域扩展进客户区，左右和下边框仍然保留给系统，用于原生 resize、Aero Snap 和 DWM 阴影。不会调用 `DwmExtendFrameIntoClientArea`，因此不会出现 Windows 10 上常见的白色边框问题。

命中测试由 `WM_NCHITTEST` 分层处理：

- **标题文字/空白区域** → `HTCAPTION`：系统拖动、双击最大化/还原；右键弹出原生系统菜单（含正确的 Restore/Move/Size/Maximize 启用状态）。
- **最大化/还原按钮** → `HTMAXBUTTON`：触发 Windows 11 Snap Layouts 悬停面板。
- **最小化/关闭按钮** → 也走 `HTCAPTION`，由 `WM_NCMOUSEMOVE` / `WM_NCLBUTTONDOWN` / `WM_NCLBUTTONUP` 维护 hover/pressed，并在抬起时执行动作。
- **左右/下边框** → `DefWindowProc` 返回的 `HTLEFT/HTRIGHT/HTBOTTOM/...`：原生缩放。
- **顶部边缘** → 手动返回 `HTTOP`，因为顶部已经并入客户区。

```cpp
// 默认高度 48 DIP，自动按窗口背景推导明暗样式。
window.setTitleBarHeight(48.0f);

crui::TitleBarStyle bar;
bar.background = crui::Color::hex(0x0B1220);
bar.topBorder = crui::Color::hex(0x05080F);  // 补画原生顶部 1px 阴影
bar.border = crui::Color::hex(0x1B2740);
bar.text = crui::Color::hex(0xE7EEFB);
bar.iconBackground = crui::Color::hex(0x5B8CFF);
bar.buttonHover = crui::Color::hex(0x172238);
bar.buttonWidth = 46.0f;
window.setTitleBarStyle(bar);
```

`TitleBarStyle` 包含背景、顶部 1px 边框、底边、标题文字、非激活文字、图标背景/文字、按钮悬停/按下、关闭按钮红色悬停态、字体和按钮宽度。标题栏默认使用窗口背景推导明暗主题；更彻底的自定义可以继承 `Window` 覆盖 `onPaintTitleBar(Painter&)`。

所有标题栏按钮都处于非客户区，宿主统一处理 `WM_NCMOUSEMOVE`、`WM_NCLBUTTONDOWN`、`WM_NCLBUTTONUP`，再交回 `Window` 绘制 hover/pressed 并执行动作。这样按钮外观完全由 D2D 控制，同时保留原生 caption 行为。Windows 11 会显示 Snap Layouts；Windows 10 没有这个面板，但最大化/还原按钮仍照常工作。

### 绘制

```text
Application::exec()
  └─ Win32 message loop
       └─ WM_PAINT
            └─ D2DPainter::beginFrame(clear)
                 └─ Window::paintTree()
                      ├─ Window::onPaint()       背景 + 自绘标题栏
                      ├─ child->paintTree()      递归（从 contentRect 开始）
                      │    ├─ save / translate
                      │    ├─ clipRect
                      │    └─ onPaint(Painter&)
                      └─ D2DPainter::endFrame()  EndDraw
```

`Widget::onPaint(Painter&)` 使用局部坐标。需要自绘时只需要这一种接口：

```cpp
class Badge : public crui::Widget {
public:
    Badge(std::string text, crui::Color color)
        : text_(std::move(text)), color_(color) {
        setPreferredSize({110.0f, 26.0f});
    }

    void onPaint(crui::Painter& painter) override {
        painter.fillRoundRect({0.0f, 0.0f, width(), height()}, 13.0f, color_);
        crui::TextStyle style;
        style.font.size = 12.0f;
        style.font.weight = 600;
        style.color = crui::Color::white();
        style.align = crui::TextAlign::Center;
        style.valign = crui::TextVAlign::Middle;
        painter.drawText(text_, {0.0f, 0.0f, width(), height()}, style);
    }

private:
    std::string text_;
    crui::Color color_;
};
```

## 渲染后端移植

`Painter` 是唯一需要移植的渲染接口：

```cpp
save() / restore()
translate(dx, dy)
clipRect(rect) -> bool
fillRect / fillRoundRect / strokeRoundRect
fillCircle / strokeCircle / drawLine
drawText / measureText
```

移植步骤：

1. 为新后端实现 `Painter`，保持 **DIP 坐标、左上原点、straight alpha、UTF-8 文本** 语义。
2. 新平台窗口宿主负责：创建原生窗口、处理 resize/DPI、把指针/键盘事件翻译成 `Window` 的内部处理函数。
3. 把 `src/platform/win32_host.*` 与 `src/application.cpp` 的消息循环替换成新平台实现。
4. 控件、布局、信号、事件回调无需修改。

当前 Direct2D 后端使用 `ID2D1HwndRenderTarget`，这是最轻的 D2D 路径；如果未来需要交换链、多 GPU 或离屏渲染，可以把 `D2DPainter` 内部替换为 `ID2D1DeviceContext`，`Painter` 接口不变。

## API 速览

| 类型 | 作用 |
| --- | --- |
| `crui::run(...)` | 最简入口：自动创建 App、显示窗口并进入消息循环 |
| `crui::App` | 单列窗口门面：标题、正文、按钮、输入框、常用控件与默认深色主题 |
| `crui::Application` | COM/DPI 初始化与 Win32 消息循环 |
| `crui::Window` | 顶层窗口、控件树根、自绘标题栏、背景/材质、最小尺寸、尺寸锁定、焦点 |
| `crui::Theme` | Dark/Light 调色板、accent、绘制期颜色映射 |
| `crui::ThemeRipple` | 从主题按钮扩散的圆形主题切换，连点直接重定向动画 |
| `crui::RippleReveal` | 面向大面积控件的通用圆形重绘动画 API |
| `crui::TitleBarStyle` | 标题栏颜色、字体、按钮宽度等样式 |
| `crui::Widget` | 基类：父子关系、bounds、可见/启用、焦点开关、裁切/图层顺序、鼠标键盘回调 |
| `crui::StackLayout` | 单轴布局 |
| `crui::Panel` | 带圆角/背景/边框的容器 |
| `crui::Label` | 文本、颜色、字体、对齐、换行 |
| `crui::Button` | 悬停/按下动画、禁用/焦点、`clicked` 信号 |
| `crui::CheckBox` | 勾选状态、`toggled(bool)` 信号 |
| `crui::RadioButton` | 分组单选、`toggled(bool)` 信号 |
| `crui::ToggleSwitch` | 开关式布尔控件、`toggled(bool)` 信号 |
| `crui::Slider` | 0..1 值、拖拽、方向键、`valueChanged(float)` 信号 |
| `crui::ProgressBar` | 0..1 进度、`valueChanged(float)` 信号 |
| `crui::TrayIcon` | 系统托盘图标、菜单、显示/隐藏/关闭到托盘 |
| `crui::TrayMenuItem` | 托盘菜单项：标题、回调、分隔符、勾选/禁用 |
| `crui::TextInputStyle` | 文本输入框字体、背景、边框、选区、光标等样式 |
| `crui::TextBox` | 单行输入、`submitted`、水平滚动 |
| `crui::TextEdit` | 多行输入、自动换行、垂直/水平滚动条、可选 Enter 提交 |
| `crui::ChatComposer` | 多行编辑器 + 附件/权限/模型选择 + 圆形发送按钮 |
| `crui::TextInput` | 共享的编辑/选区/剪贴板/IME 基类、可自定义右键菜单 |
| `crui::PasswordBox` | 密码掩码输入 |
| `crui::ComboBox` | Popup 下拉选项、键盘选择、`selectionChanged(int)` |
| `crui::SpinBox` | 数值增加/减少、范围、步进、数字键入、`valueChanged(int)` |
| `crui::ColorPicker` | Chrome 风格 SV/Hue/Alpha 可视化、WCAG 对比度提示、`setRgb/setHsv/setHsl/setHex` |
| `crui::DatePicker` | 月历 Popup、上/下月、今天、选中日、`dateChanged(CalendarDate)` |
| `crui::Image` | WIC 文件图片：PNG / JPEG / ICO，支持 Stretch / Contain / Cover |
| `crui::BackdropMaterial` | None / Acrylic / Mica / MicaAlt（DWM + DirectComposition） |
| `crui::MenuBar` | 水平菜单栏、Popup 下拉菜单 |
| `crui::Navigation` | 水平/垂直、iconfont、折叠、自适应时长滑动指示器 |
| `crui::Separator` | 水平/垂直分隔线 |
| `crui::Toast` | 右下角队列堆叠、环形倒计时、进出场动画、自绘装饰接口 |
| `crui::ToastKind` | Info / Success / Warning / Error |
| `crui::Tooltip` | 非阻塞悬浮提示、跟随鼠标、边缘翻转和自动隐藏；支持 `Widget::setTooltip` |
| `crui::ScrollView` | 垂直滚动、平滑滚轮、滚动条拖动、PageUp/PageDown/Home/End |
| `crui::GridLayout` | 等宽/权重列、行列跨度表单布局 |
| `crui::FlowLayout` | 水平流式自动换行 |
| `crui::ThemeShape` | 圆角、边框、标题栏高度 token |
| `crui::Popup` | 窗口内 overlay、外部点击/Escape 关闭、模态 |
| `crui::MessageDialog` | 异步对话框；窗口内/独立窗口、模态、Acrylic 模糊 |
| `crui::Animation` | 标量补间：from/to、duration、easing、running |
| `crui::Easing` | Linear / EaseOutCubic / EaseInOutCubic / EaseOutQuint / EaseInOutQuart / EaseOutBack / EaseOutBackSoft / EaseOutElastic |
| `crui::Signal<...>` | 轻量信号，支持 `connect` / `disconnect` |
| `crui::Painter` | 渲染抽象 |

## 已知边界与路线图

当前版本仍然刻意保持轻量，不包含：

- 语法高亮、富文本和双向文本。
- 完整的布局约束求解（基线、自动列宽、完整 Flexbox 语义）。
- 局部重绘：已按原生更新区域裁剪 D2D 绘制，控件树遍历仍整树。
- Accessibility / UI Automation。
- 可插拔跨平台窗口层；实现仍是 Win32。
- 通用时间轴、关键帧、弹簧动画。
- 线程安全；所有 UI 操作必须在创建窗口的线程。
- 托盘气泡通知和复杂多图标管理。
- `ProgressBar` 的 indeterminate 动画。

已有能力：

- `StackLayout` / `FlowLayout` / 等宽与权重 `GridLayout`
- 自动尺寸、min/max、交叉轴对齐
- Label 文本测量（需开启 `setAutoSize`）
- 垂直 `ScrollView` 和自动内容高度
- 颜色与形状 Theme token
- 主题变更自动重绘（Window 订阅 Theme listeners）

路线图：

1. 构建可靠性与文档/测试同步。
2. 完善主题作用域（窗口级主题）与剩余控件的 ThemeShape 消费。
3. 完成布局 dirty queue 默认化、脏矩形合并和多区域更新。
4. 文本查找/替换、语法高亮、Accessibility。
5. 可插拔 `WindowHost` 接口与 D3D11 swapchain 实验后端。
6. Tabs / Splitter / ListView / TableView / TreeView 等复杂控件。

## 测试

`tests/core_tests.cpp` 不需要窗口，覆盖：

- 纵向/横向布局、固定尺寸、stretch、隐藏项、移除后的重排、`contentRect` 偏移。
- 自动尺寸、min/max、FlowLayout 换行、交叉轴居中、Grid 列权重、布局 suspend/resume。
- Label 自动文本测量、ThemeColors / ThemeShape 设置与 stock color 映射。
- `sizeHint` 缓存命中与失效。
- 坐标映射与深度命中测试。
- 按钮点击/取消/键盘激活。
- 复选框鼠标/键盘切换。
- 滑块键盘步进、鼠标拖拽。
- `TextBox`/`TextEdit` 插入、删除、选区替换、Shift+方向键、Enter、只读和 UTF-8 文本。
- 文本撤销/重做、连续输入合并与程序化 setText 清空历史。
- `RadioButton` 分组互斥、`ToggleSwitch` 切换、`ProgressBar` 范围与信号。
- `setFocusable` / `showFocusRing`、`clipToBounds`、`raise/lower`。
- 信号的连接/断开。

运行：

```powershell
.\out\Debug\cruelui_tests.exe
# 或
.\out\Release\cruelui_tests.exe
```

窗口级交互（自绘标题栏拖动、双击最大化/还原、边缘缩放、最小化/关闭、标题栏按钮悬停、右键系统菜单、最大化工作区、文本输入/剪贴板/IME、托盘图标与菜单）在 demo 中手工验证；这部分需要真实 HWND、桌面会话和输入法，因此不放进无窗口测试。

## License

MIT。见 [LICENSE](LICENSE)。
