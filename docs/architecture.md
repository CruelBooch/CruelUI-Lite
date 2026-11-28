# CruelUI-Lite 架构说明

## 1. 目标与边界

CruelUI-Lite 只做三件事：

1. 维护一棵保留模式的控件树。
2. 把 Win32 输入翻译成控件树事件。
3. 通过一个窄绘图接口把控件树画到 Direct2D。

它刻意不做通用布局引擎、样式表、声明式 DSL、跨平台抽象层或控件库全家桶。目标不是替代 Qt，而是提供一套可以在一两天内读完、在几个小时里接进小工具项目的 UI 内核。

## 2. 分层

```text
┌──────────────────────────────────────────────────────────┐
│ examples/                                                │
│   demo / hello                                           │
├──────────────────────────────────────────────────────────┤
│ public API (include/crui)                                │
│   Window · TitleBarStyle · Widget · Layout · TextBox ... │
│   TrayIcon · TrayMenuItem · RadioButton · ProgressBar    │
│   只依赖 geometry/color/event/signal/painter 抽象        │
├───────────────────────────────┬──────────────────────────┤
│ Widget / Layout / Window 核心 │  Painter 抽象            │
│   src/widget.cpp              │   include/crui/painter.h │
│   src/layout.cpp              │                          │
│   src/window.cpp   自绘标题栏 │                          │
├───────────────────────────────┴──────────────────────────┤
│ 平台与后端（私有实现）                                   │
│   src/platform/win32_host.*   HWND、NC 区、DPI、输入捕获 │
│   src/platform/win32_tray.cpp Shell_NotifyIcon + 菜单    │
│   src/render/d2d_painter.*    D2D1 + DirectWrite         │
│   src/application.cpp         COM/DPI 初始化、消息循环   │
└──────────────────────────────────────────────────────────┘
```

关键约束：`include/crui/*` 不包含 `<windows.h>`、`<d2d1.h>`、`<dwrite.h>`。控件层看到的唯一绘图入口是 `crui::Painter`。`Window` 通过 PIMPL 持有 `Win32Host`，公开头文件只前置声明它。

## 3. 对象与所有权

- `Application` 不是单例强制项，但同一时间只能有一个活动的 `Application` 实例；它负责 `CoInitializeEx`、DPI awareness 和消息循环。
- `Window` 继承 `Widget`，同时拥有：
  - 一个 `Win32Host`（HWND、D2DPainter、鼠标捕获、DPI）。
  - 控件树根；子控件通过 `addChild()` 挂到 `Window` 或任意 `Widget`。
  - 焦点、hover、capture 三个“指针状态”。
- `Widget` 用 `std::vector<std::unique_ptr<Widget>>` 持有子控件。`addChild<T>()` 返回裸指针，生命周期由父控件管理。
- `Layout` 只持有 `Widget*`，不拥有控件；`Widget::removeChild()` 会通知当前 layout 移除对应 item，避免悬空指针。
- `Window` 析构时先 `detach()` 宿主，再销毁 HWND；窗口销毁过程中不会再回调已经进入析构的 `Window`。

推荐声明顺序：

```cpp
crui::Application app;                 // 先构造
crui::Window window(...);              // 后构造
// ...
return app.exec();                     // window 先析构，app 后析构
```

## 4. 坐标、DPI 与裁剪

### 4.1 坐标模型

- 公共 API 全部使用 DIP（96 DPI 下的逻辑像素）。
- `Window` 的客户端左上角是 `(0,0)`。
- 子控件 `bounds` 相对父控件左上角。
- 绘制某个控件时，坐标原点被平移到该控件左上角；`onPaint` 看到的永远是 `(0,0)..(width,height)`。
- `mapToWindow()` / `mapFromWindow()` 逐级累加/减去父控件偏移。
- 命中测试使用同样的局部坐标：父控件检查点在 `(0,0,w,h)` 内，再把点减去子控件偏移后递归。

### 4.2 DPI

- `Win32Host` 知道窗口 DPI；`GetClientRect` 得到物理像素，换算成 DIP 后调用 `Window::setBounds`。
- D2D DeviceContext 的 pixel size 是物理像素，`SetDpi(actualDpi, actualDpi)` 后绘制坐标仍然是 DIP。
- 鼠标消息的物理坐标除以 DPI scale 后进入事件系统。
- `Application` 设置 `DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2`；`WM_DPICHANGED` 时按建议矩形调整窗口并重建/调整 render target。

### 4.3 裁剪与图层

每个控件默认被父控件裁切到自己的 bounds。`Widget::setClipToBounds(false)` 会跳过这一层裁切，让控件可以绘制阴影、徽标、浮层等超出自身矩形的图层；父链上的裁切仍然保留。若需要让子控件越过某个容器边界，该容器也要关闭 `clipToBounds`。

同级控件的绘制顺序就是 `children_` 顺序，后面的覆盖前面的；命中测试按反序进行。`raise()` / `lower()` 只调整这个顺序，不改变 bounds 或布局。

`Painter::clipRect()` 是一个有状态调用：

```cpp
painter.save();
painter.translate(child.x, child.y);
if (painter.clipRect({0, 0, child.width, child.height})) {
    child->paintTree(painter);
}
painter.restore();
```

D2D 的 `PushAxisAlignedClip` 与当前 world transform 的组合行为容易踩坑。当前后端在 push 前把 transform 临时设为 identity，传入已经换算到 render target DIP 空间的矩形，再恢复 transform；`restore()` 做相反操作。这样嵌套裁剪是可预测的，控件层不需要知道这个细节。

实现约定：

- `clipRect()` 返回 `false` 表示交集为空，调用方必须跳过绘制；此时没有压入裁剪。
- 每次 `save()` 必须配对 `restore()`。
- 只支持平移变换，不支持旋转/缩放；这足够覆盖当前控件和布局。

焦点：

- `FocusPolicy` 决定点击/ Tab 是否候选。
- `Widget::setFocusable(false)` 是更直接的退出开关，优先级高于 `FocusPolicy`；同时会把当前焦点清空。
- `setShowFocusRing(false)` 只隐藏焦点装饰，不改变键盘焦点。
- `crui::setFocusRingsEnabled(false)` 是进程级开关，等价于对所有控件隐藏焦点环；运行时切换后调用 `window.invalidate()` 立即重绘。
- 按钮、复选框、单选框、开关和滑块默认允许焦点，可在实例上退出；文本框必须保持可聚焦才能编辑。
- 内置控件的焦点环向内收在 bounds 内；这样即使控件贴在容器左/上边缘，也不会依赖父级的 `clipToBounds` 才能显示完整。

### 4.4 自绘标题栏与非客户区

窗口没有原生 caption，但保留了原生的左右/下 resize frame。创建风格为 `WS_THICKFRAME | WS_SYSMENU | WS_MAXIMIZEBOX | WS_MINIMIZEBOX`，不包含 `WS_CAPTION`。标题栏默认是客户区顶部的 48 DIP 条带，由 `Window::onPaintTitleBar()` 通过同一个 D2D `Painter` 绘制：

```text
┌──────────────────────────────────────────────────────┐
│ [图标] CruelUI Lite - 简洁 Demo           –   □   ×  │ 48 DIP
├──────────────────────────────────────────────────────┤
│                                                      │
│  contentRect() -> 布局从这里开始                     │
│                                                      │
└──────────────────────────────────────────────────────┘
```

标题栏左侧默认显示可执行文件的图标资源（ID 1）；资源不存在时回退到系统应用图标。`WindowOptions::icon` 或 `Window::setIcon()` 可以传入自定义 HICON。

`WindowOptions` 可以隐藏最小化、最大化、关闭按钮，默认全部显示：

```cpp
crui::WindowOptions options;
options.maximizeButton = false;
options.closeButton = false;
crui::Window window(640, 480, "Title", options);
```

隐藏按钮不仅不绘制，也会从 `titleBarPartAt()` 和 `HTMAXBUTTON` 命中中移除。最大化按钮隐藏时窗口也会移除 `WS_MAXIMIZEBOX`。

`WindowOptions::sizeLocked` / `Window::setSizeLocked()` 锁定交互式尺寸：

- `WM_GETMINMAXINFO` 把 min/max track size 都限制为当前外框尺寸；
- `WM_NCHITTEST` 不再返回左右/下 resize 命中，也不返回顶部 `HTTOP`；
- 最大化按钮临时从绘制和命中去掉，`WS_MAXIMIZEBOX` 移除；
- `SC_SIZE` / `SC_MAXIMIZE` 被拒绝，已最大化时先恢复；
- 保留 `WS_THICKFRAME`，因此 DWM 阴影和原生边框仍存在；
- 锁定只限制用户交互，程序化 `SetWindowPos` 仍可改变尺寸。

需要完全自绘标题栏时，设置 `Window::setTitleBarPainter()`；默认图标、标题和按钮绘制会被跳过，回调收到标题栏矩形。标题按钮仍可通过 `captionButtonRect()` 获取命中矩形，用户自行绘制。

标题按钮默认执行内置动作；`setCaptionButtonHandler()` 可以替换为手动绑定。无论是否设置 handler，`captionButtonClicked` 都会发出。内置动作和手动绑定共用同一套 `CaptionButton` 枚举与命中测试。

Win32 消息配合：

| 消息 | 处理 |
| --- | --- |
| `WM_NCCALCSIZE` | 保留左右/下 frame；客户区从顶部 caption 开始扩展。最大化时顶部也按 frame 内缩 |
| `WM_GETMINMAXINFO` | 应用最小尺寸；`sizeLocked` 时把 min/max track size 都固定为当前外框尺寸 |
| `WM_NCHITTEST` | 先用 `DefWindowProc` 保留原生 resize 命中；最大化按钮可见时返回 `HTMAXBUTTON`；顶部边缘手动返回 `HTTOP`；标题栏返回 `HTCAPTION`；其余 `HTCLIENT` |
| `WM_SYSCOMMAND` | `sizeLocked` 时拒绝 `SC_SIZE` / `SC_MAXIMIZE` |
| `WM_NCMOUSEMOVE` | 按光标位置更新标题按钮 hover，然后交给 `DefWindowProc`（这一步对 Snap Layouts/点击协同很重要） |
| `WM_NCLBUTTONDOWN/UP` | 所有标题按钮都是非客户区：DOWN 记录 pressed 并阻断默认拖动，UP 执行最小化/最大化/关闭 |
| `WM_NCLBUTTONDBLCLK` | 由 `DefWindowProc` 处理 `HTCAPTION`，自动最大化/还原 |
| `WM_NCRBUTTONUP` | 更新 `GetSystemMenu()` 的 Restore/Move/Size/Maximize 状态，再 `TrackPopupMenu()` |
| `WM_ACTIVATE` | 同步标题栏激活配色，然后交给 `DefWindowProc` |

`HTCAPTION` 是保留原生体验的关键：拖动、双击最大化/还原、拖到屏幕边缘 Aero Snap 都不需要自己实现。标题栏按钮也处于非客户区，`WM_NCMOUSEMOVE` 维护 hover，`WM_NCLBUTTONDOWN/UP` 维护 pressed/点击；最大化按钮额外返回 `HTMAXBUTTON` 以触发 Windows 11 的 Snap Layouts。

这不是发送 `WM_MAX` 一类的模拟消息：Snap Layouts 由系统根据 `WM_NCHITTEST` 的 `HTMAXBUTTON` 返回值决定是否接管；点击仍然需要应用自己处理。

`Window::contentRect()` 返回标题栏以下的区域，`Widget::relayout()` 用它作为布局内容区。标题栏高度变化时只触发根布局重排，不需要重建窗口。

最大化时 `WM_NCCALCSIZE` 对顶部也减去 `SM_CYFRAME + SM_CXPADDEDBORDER`，因此客户区仍落在显示器工作区内，不会覆盖任务栏。

DWM 阴影来自保留下来的原生 frame。默认 `BackdropMaterial::None` 时不扩展 frame；启用 Acrylic/Mica 时，`Win32Host` 会调用 `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)` 并用 `DwmExtendFrameIntoClientArea` 把系统背景扩展到客户区。由于顶部 frame 被客户区覆盖，标题栏顶部会自行画一条 1px 的 `TitleBarStyle::topBorder`，模拟原生顶部边框；窗口投影仍由 DWM 负责。

Windows 11 会为 `HTMAXBUTTON` 区域显示 Snap Layouts；Windows 10 没有这个面板，但同一套非客户区按钮处理仍能正常最大化/还原。标题栏拖动 Snap 始终由系统完成。

### 4.5 文本输入与文本测量

`TextInput` 是 `TextBox` / `TextEdit` 的共享实现：

```text
TextInput
  ├─ TextBox    单行，Enter -> submitted，水平滚动
  └─ TextEdit   多行，Enter -> 换行，单词换行 + 垂直滚动
```

数据与索引：

- 内部用 `std::u32string` 保存 Unicode 码点，公开 API 用 UTF-8。
- `caretIndex()` / `selectionBegin()` / `select()` 使用码点索引，不是 UTF-8 字节偏移。
- 选区由 `caret_` + `anchor_` 表示；方向决定选区的哪一端跟随光标。

文本布局：

1. `Window::measureText(text, font)` 把测量委托给 `D2DPainter` / DirectWrite；公开层不出现 D2D 类型。宽度使用 `DWRITE_TEXT_METRICS::widthIncludingTrailingWhitespace`，否则单个空格会被算成 0 宽，前缀 advance 会失真。
2. `TextInput` 为每个码点测量 advance，生成前缀和。这样做避免了对每个前缀都创建一次 DirectWrite layout，长文本输入时不会退化成 O(n²)。默认字体族是 `Microsoft YaHei UI`，避免 CJK/拉丁字体 fallback 混排时基线跳动。
3. `TextEdit` 按空格优先换行；找不到空格时退化为字符级换行。单行 `TextBox` 不换行，靠 `scrollX_` 横向滚动。
4. `lineHeight` 默认从字体的 `Ag` 高度推导，也可以用 `TextInputStyle::lineHeight` 强制指定。
5. 绘制时先画选区，再逐可视行画文本，最后画光标；多行滚动对齐到行高，避免顶部出现半行。

编辑行为：

- 鼠标点击定位、拖选、Shift+点击扩展；`onMouseDown` 返回 `true` 请求捕获。
- 方向键、Home/End、Ctrl+方向键按码点/单词移动；Shift 扩展选区。
- `TextBox` 的 Enter 触发 `submitted`，不写入换行；`TextEdit` 写入 `\n`。
- `Ctrl+C/X/V` 走宿主剪贴板：`Window::clipboardText()` / `setClipboardText()` 在 Win32 层用 `CF_UNICODETEXT`。
- `setReadOnly(true)` 仍允许选择和复制，但拒绝插入/删除。
- `TextBox`/`TextEdit` 的长文本滚动由编辑光标驱动；`TextEdit` 额外接受滚轮。

IME：

- `Win32Host` 处理 `WM_IME_STARTCOMPOSITION` / `WM_IME_COMPOSITION` / `WM_IME_ENDCOMPOSITION`。
- `GCS_COMPSTR` 通过 `Window::handleHostImeComposition()` 交给焦点控件，在光标处绘制组合串下划线预览。
- `GCS_RESULTSTR` 转成码点后走 `handleHostTextInput()`，最终进入普通插入路径。

IME 跟随：

- `TextInput::imeCaretRect()` 返回焦点光标在窗口客户区中的 DIP 矩形；其他自定义控件也可以覆盖 `Widget::imeCaretRect()`。
- `Window::updateImePosition()` 把该矩形交给 `Win32Host`。
- `Win32Host` 按窗口 DPI 转成客户区物理像素，调用 `ImmSetCompositionWindow()`（`COMPOSITIONFORM` + `CFS_POINT`）和 `ImmSetCandidateWindow()`（`CANDIDATEFORM` + `CFS_EXCLUDE`，排除光标矩形）。
- 触发点包括：光标移动、选区变化、文本编辑、滚轮滚动、焦点进入、窗口移动/缩放、DPI 变化、`WM_IME_STARTCOMPOSITION`、`WM_IME_COMPOSITION` 和 `IMN_OPENCANDIDATE`。
- 候选窗仍由系统 IME 绘制；框架只提供光标矩形和组合串预览。IMM 坐标使用客户区像素，不乘窗口偏移，也不使用屏幕坐标。

`TextBox` 的提交语义由 `Widget::onPointerPressOutside()` 辅助：只有左键按下且命中点不在输入框子树内时才调用；Tab 焦点切换、窗口失活和程序化 `setFocusWidget()` 都不会触发提交。Enter 仍然每次都提交。

当前文本输入刻意不包含：撤销/重做、光标闪烁和双向文本排版。索引以码点为单位，不处理组合字素簇（grapheme cluster）。

### 4.6 其他控件

- `RadioButton`：选中时遍历父控件的直接子控件，把同 `group` 的其他 `RadioButton` 取消选中。分组只发生在同一父控件内；需要跨容器分组时应放进同一个面板。
- `ToggleSwitch`：无动画的布尔开关，状态、hover、pressed、焦点和 `toggled(bool)` 与 `CheckBox` 一致。
- `ProgressBar`：0..1 的只读进度控件，`valueChanged(float)` 用于外部同步；不参与焦点遍历。
- 三者都只通过 `Painter` 绘制，不引入新平台依赖。

### 4.7 系统托盘

`TrayIcon` 使用一个独立的隐藏顶层窗口（类名 `CruelUI.TrayIcon`，`WS_EX_TOOLWINDOW`），而不是占用主窗口：

- 构造时创建隐藏窗口并加载默认图标；`show()` 调 `Shell_NotifyIconW(NIM_ADD)`。
- `NOTIFYICONDATAW` 的 `uCallbackMessage` 是 `WM_APP + 0x331`，回调窗口收到 `WM_LBUTTONUP` / `WM_LBUTTONDBLCLK` / `WM_RBUTTONUP`。
- 左键切换 `Window::show()` / `Window::hide()`；双击强制显示。
- 右键每次动态构建 `HMENU`，用 `TrackPopupMenu(TPM_RETURNCMD)` 取命令，再调用 `TrayMenuItem::onClick`。
- 监听 `TaskbarCreated`，Explorer 重启后重新 `NIM_ADD`。
- `setIconFile()` 用 `LoadImageW(..., IMAGE_ICON, LR_LOADFROMFILE)` 替换图标；默认使用系统应用图标。
- `TrayIcon` 的生命周期必须短于它引用的 `Window`；示例中 `TrayIcon` 在 `Window` 之后声明。

关闭到托盘：

- `Window::setCloseToTray(true)` 设置宿主标志。
- `WM_CLOSE` 在该标志开启且不是强制关闭时只 `ShowWindow(SW_HIDE)`。
- `Window::close()` 设置 `forceClose_` 后重新投递 `WM_CLOSE`，因此托盘菜单的 Exit 能真正销毁窗口并结束消息循环。

### 4.8 动画

动画不引入独立线程，也不常驻定时器：

1. `Animation` 只保存 `from/to/value/duration/elapsed/easing/running`，`tick(dt)` 计算标量值。
2. 控件开始动画时调用 `Widget::requestAnimation()`；`Window` 启动宿主定时器。
3. 宿主为动画启动一个按需工作线程；线程循环调用 `DwmFlush()`，等待下一次 DWM 合成。
4. 线程用 `framePending_` 做背压，只投递一个 `WM_APP` 帧消息；UI 线程处理时再 tick，避免消息队列积压。
5. `WM_APP` 处理帧后同步 `UpdateWindow()` 强制出帧；DirectComposition swapchain 使用 `Present(0)`，不再额外等待 vsync。这样不会出现 `DwmFlush` + `Present(1)` 的双等待。
6. `Window::handleHostAnimationTick()` 计算 `steady_clock` 的帧间隔并 clamp 到 100ms，调用 `Widget::tickAnimations(dt)`。
7. `tickAnimations` 先调用当前控件的 `onAnimationFrame(dt)`，再递归子树；任意一个返回 `true` 就继续。
8. 每帧整窗 `invalidate()`；全部动画结束后停止并 join 帧线程，不会留下空闲轮询或高精度计时器。

内置使用：

- `Button`：hover / press 背景颜色过渡。
- `CheckBox`：勾选填充/勾号淡入。
- `RadioButton`：选中背景、边框和圆点过渡。
- `ToggleSwitch`：滑块位置和轨道颜色过渡。
- `ProgressBar`：逻辑值立即更新，填充位置用动画追赶。
- `TextBox` / `TextEdit`：焦点边框颜色和宽度过渡。
- `ScrollView`：滚轮和 PageUp/PageDown 平滑滚动。
- `Popup`：非模态层 6 DIP 滑入。
- `MessageDialog`：卡片 12 DIP 上滑入场。

限制：只有标量补间；没有时间轴、关键帧、弹簧、暂停/反向编排或每属性动画对象。自定义控件可以组合多个 `Animation`，并在 `onAnimationFrame` 中一起 tick。

全局开关：

- `crui::setAnimationsEnabled(false)` 后，`Animation::start()` 直接 snap；
- 已经在运行的动画在下一次 `tick()` 直接把值设为 target 并停止；
- 控件逻辑状态不依赖动画完成，因此关闭动画不会影响最终值和事件；
- 控件在 `Animation::running()` 为 false 时不再调用 `requestAnimation()`，避免启动一次无意义的帧定时器。

### 4.9 开发者门面 App

`crui::App` / `crui::run` 是核心 API 之上的薄门面，不替代 `Window`/`Widget`：

- 自动构造模式下，`App` 用 `unique_ptr` 持有 `Application` 和 `Window`，销毁顺序保证 `Window` 先释放、`Application` 后释放；
- `App(Window&)` 借用外部窗口，不接管生命周期；调用方必须先创建 `Application`，再创建 `Window`；
- 构造时完成深色主题、标题栏高度、最小尺寸和默认单列 `StackLayout`；
- `title` / `text` / `button` / `input` / `textArea` / `checkBox` / `toggle` / `slider` / `progress` / `radio` 都只做默认尺寸和样式，然后转调核心控件；
- `add<T>()` 仍走 `Window::addChild` + 默认布局；
- `app.window()`、`app.layout()` 暴露底层对象，复杂布局不受门面限制；
- `crui::run(title, width, height, build)` 负责创建、构建、显示并 `exec()`，适合最小示例。

门面只减少样板代码，不增加新的渲染/事件路径，因此动画、DPI、焦点和托盘行为与直接用 `Window` 完全一致。

### 4.10 滚动、网格与 Overlay

**GridLayout**：

- 等宽列，列宽由内容宽度扣除 margin 和列间距后均分；
- 行高取该行单行控件的最大 `sizeHint().height`；
- 支持 `rowSpan` / `columnSpan`，跨行控件需要的高度不足时补到跨行区域最后一行；
- `add/remove/setColumns/setSpacing` 会通过 `host_->relayout()` 刷新。

**ScrollView**：

- content 是普通子控件，高度可以大于 viewport；
- content 的 bounds 高度设置为内容高度，y 偏移为 `-scrollY_`；
- ScrollView 自身 bounds 作为裁剪区域，content 超出部分由父级 clip 裁掉；
- 右侧 `ScrollViewBar` 负责轨道、thumb、拖动和点击翻页；
- `onChildGeometryChanged` 让 content 的 preferredSize 变化后自动刷新滚动条；
- 只实现垂直滚动。

**Popup / Overlay**：

- Popup 是 Window 的直接子控件，不是新的 HWND；
- Window 维护一个 `activePopup_`；打开新 Popup 会关闭旧 Popup；
- 鼠标按下时，如果点击在 Popup 外且 `closeOnOutsideClick` 为 true，Window 关闭 Popup 并消费该点击；
- Escape 在 Window 层关闭活动 Popup；
- Popup 的 bounds 使用窗口坐标，包括标题栏；
- ComboBox、MessageDialog 都复用同一个 Popup。

**ComboBox / MessageDialog**：

- ComboBox 用普通按钮 + Popup 列表实现，不引入 ListBox；
- MessageDialog 用全窗口 Popup + 半透明遮罩 + 居中卡片实现，按钮回调是异步的；
- 两者都不创建原生顶层窗口，因此不会脱离主 Window 的焦点和裁剪体系。

**Toast / Tooltip**：

- 两者都是 Window 的直接子控件，不进入 Window 的布局，也不改变 activePopup；
- Toast 使用右下角固定偏移和最多 3 条的队列，包含类型图标、标题、消息、关闭按钮和右侧环形剩余时间；
- 默认样式不再绘制左侧竖线，卡片背景、边框和图标保持一致；
- `ToastOptions::customPainter` 在默认背景之后、内容之前调用，可替换默认图标/进度装饰；
- Toast 用 `Animation` 做新条目滑入、旧条目让位和退出滑出，退出结束后才从队列移除；
- Tooltip 会避让窗口边缘，默认 3.5 秒自动隐藏，鼠标点击时由 Window 统一隐藏；
- Tooltip 设置 `setHitTestEnabled(false)`，避免鼠标移到 tooltip 上时它被 Window 当成 hover 目标并在同一次 move 中删除；
- 两者都用 `onAnimationFrame` 计时，不依赖 `Animation`，所以全局关闭动画不会阻止自动隐藏；
- 不阻塞点击，适合状态通知和轻量提示。

**Navigation**：

- 单一自绘控件维护条目、Hover、焦点和选中状态；
- 条目由 `NavigationItem { text, icon }` 组成，icon 使用独立 `NavigationStyle::iconFont` 绘制；
- 垂直导航可 `setCollapsed(true)`，只保留 icon 并把宽度收缩到 `collapsedWidth`；
- 选中指示器是一个圆角矩形，使用 `EaseOutBackSoft` 在旧/新条目矩形之间插值，并保留很小幅度的回弹；
- 动画时长按旧/新条目的距离自适应：`0.18s + min(0.22s, distance / 800)`；
- 鼠标点击时抑制焦点框；只有键盘焦点才绘制淡入焦点框，避免选中胶囊和焦点框同时跳变；
- 水平和垂直共用同一套条目布局，只改变主轴；
- 没有子 Button，鼠标命中由 `itemAt()` 计算，避免指示器 z-order 问题。

**ColorPicker / DatePicker / Image**：

- ColorPicker 的 Popup 是 Chrome 风格可视化：SV 色域、Hue 滑条、Alpha 滑条、HEX 输入和预设色板；
- 颜色模式通过 `setRgb` / `setHsv` / `setHsl` / `setHex` 独立 API 提供，不在 UI 中列模式 Tab；
- 颜色转换在控件内部完成，色域、滑条、HEX 和预览共享同一份 Color 状态；
- 选色器会按 sRGB 相对亮度计算颜色对白底/黑底的 WCAG 对比度，并显示 AA / AAA / 未通过；
- SV 色域和滑条使用 `Painter::fillLinearGradient()`，由 D2DPainter 映射到 D2D1 LinearGradientBrush；
- DatePicker 的弹层是自绘月历网格：上/下月、今天、选中日，不创建原生日历窗口；
- Image 通过 `Painter::drawImage()` 交给 D2DPainter，支持 Stretch / Contain / Cover；
- D2DPainter 用 WIC 解码文件并缓存 `ID2D1Bitmap`，设备资源丢失时清空图片缓存；
- Contain 按原始宽高比居中；Cover 按宽高比填满并裁剪到控件矩形；
- 缺失或无法解码的文件直接不绘制，不影响布局。

### 4.11 主题与颜色映射

`Theme` 保存进程级 `ThemeMode`、accent 和一组语义化 `ThemeColors`：

- Dark / Light 两套 token；
- `setAccent()` 重新生成 palette，并递增 revision；
- **不要求重建控件树**：`D2DPainter::toColor()` 在创建画刷前统一调用 `Theme::mapColor()`；
- 深色 Gallery 的既有颜色会被映射到亮色 token；中性色按亮度做兜底转换，accent/白字/状态色保持；
- 已经属于当前 light palette 的颜色会直接放行，避免二次映射；
- `Painter::setThemeColorMapping(false)` 可临时绕过映射；ColorPicker 的色域、色相条、alpha 条、预览块和主 swatch 都用它保持真实颜色；
- `ThemeRipple` 是 Window 直接子控件：先在 `EndDraw` 之后复制旧帧，再切换主题；之后每帧把旧帧以 2 DIP 高的条带裁切在圆外画出，圆内保留新主题；
- 标题栏主题按钮把它自己的中心作为扩散圆心；深→亮显示白圆，亮→深显示黑圆；
- 过渡期间新的 `ThemeRipple::play()` 会直接 `retargetTheme()`：目标为旧主题时把半径从当前值收回到 0，目标为新主题时继续推到 1；`Theme::requestedMode()` 让连点按“已请求目标”交替；
- 动画到达目标后不立即销毁 overlay，而是保留 0.65 秒 grace；期间的点击继续 `retargetTheme()`，只有 grace 结束才 finish；
- 圆形揭示 overlay 设置 `setHitTestEnabled(false)`：仍然全窗绘制，但不参与命中测试，因此过渡期间按钮、hover 和导航仍可交互；
- `RippleReveal` 复用同一套旧帧捕捉和圆外裁切，但 apply 回调由调用方提供，可用于 ScrollView、卡片等大面积控件；泛型揭示与主题揭示互斥。
- 标题栏主题按钮用 `CaptionButton::Theme`，glyph 来自 `Segoe MDL2 Assets` 的 sun/moon。

这套方案让旧样式代码也能获得亮/暗主题，但映射是启发式的；新控件应优先直接使用 `Theme::colors()`。

## 5. 绘制流程

```text
WM_PAINT
  BeginPaint
  if (!painter.ready()) painter.attach(hwnd, clientPixelSize, dpi)
  painter.beginFrame(window.background())
    - BeginDraw
    - SetDpi
    - Clear（材质模式下 alpha = 0）
    - reset translate / clip / save stacks
  window.paintTree(painter)
    - Window::onPaint  // 背景 + onPaintTitleBar
    - for each visible child:  // 由 contentRect 排除标题栏
        save
        translate(bounds.x, bounds.y)
        if clipRect(0,0,bounds.w,bounds.h):
            child.paintTree
        restore
  painter.endFrame()
    - EndDraw
    - DirectComposition: swapchain Present + composition Commit
    - D2DERR_RECREATE_TARGET -> discard device resources, invalidate
  EndPaint
```

当前是整窗重绘。`invalidate()` 只做 `InvalidateRect(hwnd, nullptr, FALSE)`。窗口小、控件少时这是最简单且可预测的策略；后续可以在 `Window` 内部合并脏矩形，而不改变 `Widget` API。

### 设备丢失

`ID2D1RenderTarget::EndDraw()` 可能返回 `D2DERR_RECREATE_TARGET`。`D2DPainter::endFrame()` 会释放 target、brush 和合成资源；宿主在下一次 `WM_PAINT` 时重新 `attach()`。字体格式缓存保留。

### DirectComposition 背景材质

- 窗口使用 `WS_EX_NOREDIRECTIONBITMAP`；
- D3D11 + DXGI flip swapchain（`DXGI_ALPHA_MODE_PREMULTIPLIED`）提供透明客户区；
- DirectComposition 把 swapchain 作为 visual 挂到 HWND；
- D2D DeviceContext 绘制到 swapchain back buffer；
- `Window::setBackdropMaterial()` 只改变 DWM 系统背景和清屏 alpha，不改变控件 API；
- 页面需要透明背景，系统材质才能透出。

## 6. 事件流

### 鼠标

```text
WM_MOUSEMOVE
  if captured: send to captured, stop
  target = deepestHitTest(pos)
  if target changed: leave(old) / enter(new)
  send onMouseMove(target), bubble to parents until handled

WM_LBUTTONDOWN
  target = deepestHitTest(pos)
  focusCandidate(target) -> setFocusWidget
  send onMouseDown(target), bubble until a handler returns true
  if handled: captured = handler; SetCapture(hwnd)

WM_LBUTTONUP
  if captured:
      clear captured
      send onMouseUp(captured) even if point is outside
      ReleaseCapture
      refresh hover
  else: normal hit-test + bubble
```

- `MouseEvent::position` 是接收控件的局部坐标；`windowPosition` 是客户端 DIP 坐标。
- 控件通过 `onMouseDown` 返回 `true` 表示请求捕获。
- `Button` 在按下时进入 pressed，在控件内抬起才发 `clicked`；在外部抬起则取消。
- `CheckBox` 同理，在内部抬起才切换。
- `Slider` 在按下后捕获，移动时持续更新值，`onCaptureLost()` 兜底重置拖拽状态。

标题栏完全走非客户区鼠标路径：

```text
WM_NCHITTEST
  ├─ 窗口边缘 -> HTRIGHT/HTBOTTOM/... -> 原生缩放
  ├─ 最大化按钮 -> HTMAXBUTTON        -> Windows 11 Snap Layouts
  ├─ 顶部 resize 带 -> HTTOP          -> 原生顶部缩放
  └─ 标题栏 -> HTCAPTION
       -> WM_NCMOUSEMOVE
       -> WM_NCLBUTTONDOWN / WM_NCLBUTTONUP
       -> Window::titleBarPartAt / titleBarPressed_ / titleBarHover_
       -> Window::performTitleBarAction

最大化/关闭/最小化都走同一套非客户区按钮逻辑；
标题文字区域交给 DefWindowProc 进行拖动、双击最大化、右键系统菜单。
```

标题栏按钮的 hover/pressed 状态由 `Window` 维护，不污染普通控件树；按钮区的 hover/pressed 背景仍由 D2D 统一绘制。`WM_NCMOUSEMOVE` 处理完后继续交给 `DefWindowProc`，否则 Windows 11 的 Snap Layouts 与后续点击协同会不稳定。

### 焦点与键盘

- `FocusPolicy::{None, ClickFocus, TabFocus, StrongFocus}`。
- 点击把焦点交给最近的 `ClickFocus`/`StrongFocus` 祖先。
- Tab / Shift+Tab 由 `Window::focusNext()` 处理；只遍历可见、启用的 `TabFocus`/`StrongFocus` 控件。
- 键盘事件从焦点控件向上冒泡。
- `Button`：Enter / Space 触发 `clicked`。
- `CheckBox`：Space 切换。
- `Slider`：方向键、Home、End 调整值。

### 捕获丢失

`Window` 在以下情况清理 `focused_` / `hovered_` / `captured_`：

- 控件被移除（`notifyWidgetRemoved`）。
- 控件被隐藏或禁用（`notifyWidgetStateChanged`）。
- 原生窗口收到 `WM_CAPTURECHANGED`。

这避免布局/业务代码删除控件后，窗口仍持有悬空指针。

## 7. 布局

`Layout` 是一个极小的接口：

```cpp
virtual void apply(Widget& parent, const Rect& content) = 0;
virtual void onChildRemoved(Widget& child);
```

`StackLayout` 的算法：

1. `content` 先减 margin。
2. 过滤不可见、父控件不是目标父控件的 item。
3. 固定项取 `sizeHint()` 的主轴尺寸；stretch 项忽略 hint。
4. 可用主轴空间减固定项和间距，得到 flexible。
5. 按 stretch 比例分配 flexible。
6. 逐项 `setBounds`；副轴拉满内容区。

`Widget::setPreferredSize()`、`setVisible()`、`StackLayout::add()/remove()/setSpacing()/setMargin()/setDirection()`、`removeChild()` 都会触发父控件重排。布局本身不缓存测量结果。

## 8. 文本

- 公共 API 使用 UTF-8 `std::string` / `std::string_view`。
- D2D 后端用 `MultiByteToWideChar` 转 UTF-16，`IDWriteTextFormat` 按 `(family, size, weight, italic, align, valign, wrap)` 缓存。
- `IDWriteTextLayout` 每次绘制创建；对当前小工具规模的界面足够。若将来文本非常多，可以在 `Label` 中缓存布局，按宽度/文本失效。
- `TextStyle` 支持水平/垂直对齐、换行、省略号。
- 字体回退由 DirectWrite 完成，CJK 文本不需要额外配置。

## 9. 后端移植清单

替换渲染器：

1. 新建 `MyPainter final : public Painter`。
2. 坐标系保持 DIP；`save/restore` 必须同时恢复 transform 和 clip。
3. `clipRect` 返回 false 时不要压入裁剪；调用方会跳过子树。
4. 文本按 UTF-8 输入处理；没有字体时做平台回退。
5. 颜色按 straight alpha、sRGB 处理；`Color` 的 alpha 是 0..1。
6. 实现 `fillLinearGradient`：至少支持多 stop、水平/垂直和透明度。
7. 实现 `drawImage` / `ImageFit`：解码 PNG/JPEG/ICO，Contain 居中、Cover 裁剪。

替换窗口层：

1. 新建 `MyHost`，负责原生窗口、尺寸/DPI 变化、鼠标捕获、焦点。
2. 把输入翻译成 `Window` 的内部处理函数（`handleHostMouseDown` 等），或把 `Window` 的 friend 换成新的 host 接口。
3. 把 `Window` 的 `Win32Host` PIMPL 替换为平台 host；公开 API 不变。
4. 用新的消息循环替代 `Application::exec()`。

控件、布局、信号完全不感知平台。

## 10. 设计取舍

- **不保存绘制指令**：保留模式体现在控件状态，而不是 display list。绘制是即时的 `Painter` 调用。这样少一层内存和失效管理，代价是整窗重绘。
- **D2D DeviceContext + DirectComposition**：客户区有真实 alpha，可承载 DWM Acrylic/Mica；代价是需要 D3D11/DXGI/DComp 和透明窗口样式。当前宿主始终使用 `WS_EX_NOREDIRECTIONBITMAP` + DirectComposition，不再依赖不透明 HwndRenderTarget。
- **平移-only 变换**：控件和裁剪简单；没有旋转/缩放控件需求。
- **单轴布局**：比约束求解器少一个数量级的代码，但对齐/网格需要用户自己组合控件。布局读取 `sizeHint()`，不会为了文本宽度反向调用 DirectWrite 重新测量；需要精确文本宽度时在控件里覆盖 `sizeHint()` 或使用显式尺寸。
- **父控件独占所有权**：避免垃圾回收/引用计数；用 `removeChild` 显式表达“删除”。
- **信号不做生命周期跟踪**：轻量，但调用方要保证捕获对象存活。

## 11. 未来工作

1. 脏矩形：`invalidate(const Rect&)` + 区域合并；`Widget` 事件不必改变。
2. `ScrollView`：视口裁剪 + 滚轮/滚动条；`Painter` 已支持嵌套裁剪。
3. 高级动画：关键帧、时间轴、弹簧、暂停/反向编排；当前已有标量 `Animation` 和按需帧线程。
4. 无障碍：UIA provider，暴露控件角色、名称、值。
5. 跨平台：先抽出 `WindowHost` 接口，再接 Cocoa/X11/Wayland；D2D 后端可换成 Skia/Cairo/Metal。
