// Gallery 单文件入口 / Gallery single-file entry point.
// 内容结构：外壳 → 分组注册 → 页面 builder；所有页面共享同一套 UI helpers。
// Content structure: shell -> grouped registry -> page builders, sharing one UI kit.

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "crui/crui.h"

namespace gallery {

using namespace crui;

// ===== UI palette and shared helpers =====

// 页面与外壳使用的固定深色调色板 / Fixed dark palette used by the shell.
inline const crui::Color kWindow = crui::Color::hex(0x080D18);
inline const crui::Color kSidebar = crui::Color::hex(0x0D1422);
inline const crui::Color kCard = crui::Color::hex(0x101A2C);
inline const crui::Color kBorder = crui::Color::hex(0x1E2B42);
inline const crui::Color kText = crui::Color::hex(0xE7EEFB);
inline const crui::Color kMuted = crui::Color::hex(0x8A9AB7);
inline const crui::Color kDim = crui::Color::hex(0x5D6D89);
inline const crui::Color kAccent = crui::Color::hex(0x5B8CFF);
inline const crui::Color kAccentSoft = crui::Color::hex(0xB9D0FF);
// 辅助色 / Supporting color.
inline const crui::Color kGreen = crui::Color::hex(0x45D6A4);

// 向 StackLayout 添加固定高度的文本标签。
// Adds a fixed-height text label to a StackLayout.
crui::Label* addLabel(crui::Widget& parent,
                      crui::StackLayout& layout,
                      std::string text,
                      float size,
                      int weight,
                      crui::Color color,
                      float height,
                      bool wrap = false);

// 创建 Gallery 标准卡片，并加入父布局。
// Creates the standard Gallery card and appends it to the parent layout.
crui::Panel* addCard(crui::Widget& parent, crui::StackLayout& layout, float height);

// 创建透明水平行，用于按钮组和状态展示。
// Creates a transparent horizontal row for button groups and status lines.
crui::Panel* addRow(crui::Widget& parent, crui::StackLayout& layout, float height);

// 页面统一的 eyebrow / 标题 / 副标题区域。
// Shared eyebrow/title/subtitle block for every page.
void addPageHeader(crui::Panel& page,
                   crui::StackLayout& layout,
                   const char* eyebrow,
                   const char* title,
                   const char* subtitle);

// 页面底部的代码示例卡片。
// Code-sample card shown at the bottom of a page.
crui::TextEdit* addCodeCard(crui::Panel& page,
                            crui::StackLayout& layout,
                            const char* code,
                            float height);

// 共享控件样式 / Shared control styles.
crui::TextInputStyle textInputStyle();
crui::CheckBoxStyle checkBoxStyle();
crui::RadioButtonStyle radioStyle();
crui::ToggleSwitchStyle toggleStyle();
crui::SliderStyle sliderStyle();
crui::ProgressBarStyle progressStyle();
crui::ButtonStyle secondaryButtonStyle();

// ----- shared helper implementations -----

using namespace crui;

// 添加标签并注册到垂直布局。/ Add a label and register it with the layout.
Label* addLabel(Widget& parent,
                StackLayout& layout,
                std::string text,
                float size,
                int weight,
                Color color,
                float height,
                bool wrap) {
    auto* label = parent.addChild<Label>(std::move(text), size, weight);
    label->setColor(color);
    label->setWrap(wrap);
    label->setPreferredSize({400.0f, height});
    layout.add(*label);
    return label;
}

// 标准卡片：背景、边框、圆角和固定高度。/ Standard card: fill, border, radius, height.
Panel* addCard(Widget& parent, StackLayout& layout, float height) {
    auto* card = parent.addChild<Panel>();
    card->setBackground(kCard);
    card->setBorder(kBorder, 1.0f);
    card->setCornerRadius(14.0f);
    card->setPreferredSize({400.0f, height});
    layout.add(*card);
    return card;
}

// 透明水平容器，子项由调用者显式加入。/ Transparent horizontal container; callers add children.
Panel* addRow(Widget& parent, StackLayout& layout, float height) {
    auto* row = parent.addChild<Panel>();
    row->setBackground(Color::transparent());
    row->setPreferredSize({400.0f, height});
    layout.add(*row);
    row->setLayout<StackLayout>(StackLayout::Direction::Horizontal, 10.0f);
    return row;
}

// 所有页面共用的三级标题结构。/ Shared three-tier page heading.
void addPageHeader(Panel& page,
                   StackLayout& layout,
                   const char* eyebrow,
                   const char* title,
                   const char* subtitle) {
    addLabel(page, layout, eyebrow, 9.0f, 700, kAccent, 14.0f);
    addLabel(page, layout, title, 28.0f, 750, kText, 38.0f);
    addLabel(page, layout, subtitle, 12.0f, 400, kMuted, 20.0f, true);
}

// 代码卡使用等宽字体，并关闭自动换行。/ Code card uses a monospaced font with wrapping disabled.
TextEdit* addCodeCard(Panel& page, StackLayout& layout, const char* code, float height) {
    auto* card = addCard(page, layout, height);
    auto* cardLayout = card->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 8.0f, Insets{18.0f, 14.0f, 18.0f, 14.0f});

    // 标题行：左侧名称，右侧提示代码只读且可选择复制。
    // Header row: title on the left and a read-only/copy hint on the right.
    auto* header = card->addChild<Panel>();
    header->setBackground(Color::transparent());
    header->setPreferredSize({1.0f, 18.0f});
    cardLayout->add(*header);
    auto* headerLayout = header->setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 8.0f, Insets{});
    auto* codeTitle = addLabel(*header, *headerLayout, "代码", 12.0f, 650, kAccentSoft, 18.0f);
    codeTitle->setPreferredSize({48.0f, 18.0f});
    auto* headerSpacer = header->addChild<Widget>();
    headerSpacer->setPreferredSize({1.0f, 1.0f});
    headerLayout->add(*headerSpacer, 1.0f);
    auto* copyHint =
        addLabel(*header, *headerLayout, "只读 · 可选择复制", 9.5f, 500, kDim, 18.0f);
    copyHint->setPreferredSize({120.0f, 18.0f});

    // 复制按钮复制完整代码，而不只是当前选区。
    // Copy button copies the whole snippet, not only the current selection.
    ButtonStyle copyStyle;
    copyStyle.background = Color::hex(0x17233A);
    copyStyle.hoverBackground = Color::hex(0x1D2B47);
    copyStyle.pressedBackground = Color::hex(0x223352);
    copyStyle.textColor = kAccentSoft;
    copyStyle.borderColor = kBorder;
    copyStyle.borderWidth = 1.0f;
    copyStyle.cornerRadius = 5.0f;
    copyStyle.font.size = 9.5f;
    auto* copy = header->addChild<Button>("复制");
    copy->setStyle(copyStyle);
    copy->setPreferredSize({52.0f, 18.0f});
    copy->setTooltip("复制全部代码");
    headerLayout->add(*copy);

    // 代码区域用只读 TextEdit，而不是 Label，支持鼠标选中和 Ctrl+C。
    // Use a read-only TextEdit instead of a Label so code can be selected and
    // copied with the mouse, Ctrl+C, or the context menu.
    TextInputStyle codeStyle;
    codeStyle.font.family = "Cascadia Mono";
    codeStyle.font.size = 10.5f;
    codeStyle.background = Color::transparent();
    codeStyle.border = Color::transparent();
    codeStyle.focusBorder = Color::transparent();
    codeStyle.text = Color::hex(0xB7C7E3);
    codeStyle.placeholder = kDim;
    codeStyle.selection = Color::hex(0x5B8CFF, 0.30f);
    codeStyle.caret = kAccent;
    codeStyle.padding = Insets{0.0f, 0.0f, 4.0f, 0.0f};
    codeStyle.cornerRadius = 0.0f;
    codeStyle.lineHeight = 17.0f;
    codeStyle.showFrame = false;

    auto* editor = card->addChild<TextEdit>();
    editor->setStyle(codeStyle);
    editor->setReadOnly(true);
    editor->setWordWrap(false);
    editor->setText(code, false);
    editor->setCaretIndex(0);
    editor->setPreferredSize({720.0f, height - 54.0f});
    cardLayout->add(*editor, 1.0f);

    copy->clicked.connect([editor, copy] {
        if (Window* owner = editor->window()) {
            owner->setClipboardText(editor->text());
            copy->setText("已复制");
        }
    });
    return editor;
}

// 文本输入 / Text input.
TextInputStyle textInputStyle() {
    TextInputStyle style;
    style.font.family = "Microsoft YaHei UI";
    style.font.size = 14.0f;
    style.background = Color::hex(0x0A111E);
    style.border = kBorder;
    style.focusBorder = kAccent;
    style.text = kText;
    style.placeholder = kDim;
    style.selection = Color::hex(0x5B8CFF, 0.30f);
    style.caret = kAccent;
    style.padding = Insets{12.0f, 7.0f, 12.0f, 7.0f};
    style.cornerRadius = 9.0f;
    return style;
}

// 复选、单选、开关 / Check, radio, toggle.
CheckBoxStyle checkBoxStyle() {
    CheckBoxStyle style;
    style.boxBackground = Color::hex(0x0A111E);
    style.boxBorder = Color::hex(0x34465F);
    style.checkedBackground = kAccent;
    style.checkColor = Color::hex(0x08101F);
    style.textColor = Color::hex(0xCDDAEE);
    style.font.size = 12.0f;
    return style;
}

// 单选按钮 / Radio button.
RadioButtonStyle radioStyle() {
    RadioButtonStyle style;
    style.circleBackground = Color::hex(0x0A111E);
    style.circleBorder = Color::hex(0x34465F);
    style.checkedBackground = kAccent;
    style.dot = kAccentSoft;
    style.textColor = Color::hex(0xCDDAEE);
    style.font.size = 12.0f;
    return style;
}

// 开关 / Toggle switch.
ToggleSwitchStyle toggleStyle() {
    ToggleSwitchStyle style;
    style.trackOff = Color::hex(0x1C2941);
    style.trackOn = kAccent;
    style.thumb = Color::hex(0xEAF1FF);
    style.textColor = Color::hex(0xCDDAEE);
    style.font.size = 12.0f;
    return style;
}

// 滑块与进度条 / Slider and progress bar.
SliderStyle sliderStyle() {
    SliderStyle style;
    style.track = Color::hex(0x1C2941);
    style.fill = kAccent;
    style.thumb = Color::hex(0xEAF1FF);
    style.thumbBorder = kAccent;
    style.trackHeight = 6.0f;
    style.thumbRadius = 9.0f;
    return style;
}

// 进度条 / Progress bar.
ProgressBarStyle progressStyle() {
    ProgressBarStyle style;
    style.track = Color::hex(0x1C2941);
    style.fill = kAccent;
    style.trackHeight = 7.0f;
    return style;
}

// 次要按钮，用于页面内操作和示例入口。/ Secondary button for inline actions.
ButtonStyle secondaryButtonStyle() {
    ButtonStyle style;
    style.background = Color::hex(0x17233A);
    style.hoverBackground = Color::hex(0x1D2B47);
    style.pressedBackground = Color::hex(0x223352);
    style.textColor = Color::hex(0xD6E2F5);
    style.borderColor = kBorder;
    style.borderWidth = 1.0f;
    style.cornerRadius = 10.0f;
    style.font.size = 12.0f;
    return style;
}

// ===== page contract =====

class GalleryApp;

// 稳定页面 ID，供 Overview 卡片和页面切换使用，避免裸下标。
// Stable page IDs used by overview links and page navigation instead of raw indices.
// 侧栏分组 / Sidebar groups.
enum class PageGroup {
    Start,
    Controls,
    Components,
    Window,
};

enum class PageId {
    Overview,
    Buttons,
    Text,
    Selection,
    Values,
    Layout,
    Popup,
    More,
    Media,
    Navigation,
    Material,
    ThemeDesigner,
    Count,
};

// builder 可访问的上下文；页面内容已经由 shell 创建。
// Context available to a builder; the page/header already exist.
struct PageContext {
    GalleryApp& app;             // 页面跳转 / page navigation
    crui::Window& window;        // 窗口级 API / window-level APIs
    crui::Panel& page;           // 页面根容器 / page root
    crui::StackLayout& layout;   // 页面垂直布局 / page stack layout
};

// 页面内容构建函数；标题区由 shell 负责。
// Builds page content only; the shell owns the heading.
using PageBuilder = void (*)(PageContext&);

// 一条页面声明同时驱动侧栏和内容区。
// One page declaration drives both the sidebar and the content page.
struct PageSpec {
    PageId id;              // 稳定 ID / stable ID
    PageGroup group;        // 侧栏分组 / sidebar group
    const char* navLabel;   // 侧栏文本 / sidebar text
    const char* navIcon;
    const char* eyebrow;
    const char* title;
    const char* subtitle;
    PageBuilder build;
};

// 完整页面注册表，顺序即侧栏顺序。
// Full page registry; its order is the sidebar order.
const std::vector<PageSpec>& pageSpecs();

// 所有页面 builder / All page builders.
void buildOverview(PageContext& ctx);
void buildButtons(PageContext& ctx);
void buildText(PageContext& ctx);
void buildSelection(PageContext& ctx);
void buildValues(PageContext& ctx);
void buildLayout(PageContext& ctx);
void buildPopup(PageContext& ctx);
void buildMore(PageContext& ctx);
void buildMedia(PageContext& ctx);
void buildNavigation(PageContext& ctx);
void buildMaterial(PageContext& ctx);
void buildThemeDesigner(PageContext& ctx);

// ===== application shell declaration =====

// Gallery 应用根对象。构造时创建窗口/托盘并构建所有页面，run() 只负责显示和消息循环。
// Root object. Construction builds the window, tray, shell, and pages; run()
// only shows the window and enters the message loop.
class GalleryApp final {
public:
    GalleryApp();

    int run();

    // 按稳定 ID / 侧栏下标切换页面。
    // Switch pages by stable ID or sidebar index.
    void selectPage(PageId id);
    void selectPage(int index);

    crui::Window& window() { return window_; }

private:
    // 外壳只构建一次；页面 builder 按注册表顺序执行。
    // The shell is built once; page builders run in registry order.
    void buildShell();
    void buildPages();

    // 一个侧栏分组对应一个 Navigation，页面下标保持全局连续。
    // One sidebar group maps to one Navigation; page indices stay globally
    // contiguous.
    struct SidebarGroup {
        PageGroup group;
        crui::Navigation* navigation = nullptr;
        int firstPage = 0;
        int count = 0;
    };

    // 声明顺序保证 Application 先于 Window，托盘晚于窗口创建。
    // Declaration order keeps Application before Window and TrayIcon after it.
    crui::Application application_;
    crui::Window window_;
    crui::TrayIcon tray_;
    crui::Panel* content_ = nullptr;
    crui::StackLayout* pageLayout_ = nullptr;
    std::vector<SidebarGroup> sidebarGroups_;
    std::vector<crui::Panel*> pages_;
};

// ===== page builders =====

// ===== overview =====
namespace {

using namespace crui;

struct CategoryLink {
    PageId page;
    const char* label;
};

// 分组卡片：图标 + 标题 + 描述 + 页面入口列表。
// Group card: icon, title, description, and page links.
Panel* addCategoryCard(Panel& row,
                       StackLayout& rowLayout,
                       GalleryApp& app,
                       const char* icon,
                       const char* title,
                       const char* description,
                       const std::vector<CategoryLink>& links,
                       float height) {
    auto* card = row.addChild<Panel>();
    card->setBackground(kCard);
    card->setBorder(kBorder, 1.0f);
    card->setCornerRadius(14.0f);
    card->setPreferredSize({380.0f, height});
    rowLayout.add(*card, 1.0f);

    auto* layout = card->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 6.0f, Insets{18.0f, 14.0f, 18.0f, 14.0f});

    auto* heading = card->addChild<Panel>();
    heading->setBackground(Color::transparent());
    heading->setPreferredSize({1.0f, 24.0f});
    layout->add(*heading);
    auto* headingLayout = heading->setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 8.0f, Insets{});

    auto* iconLabel = heading->addChild<Label>(icon, 13.0f, 400);
    TextStyle iconStyle;
    iconStyle.font.family = "Segoe MDL2 Assets";
    iconStyle.font.size = 14.0f;
    iconStyle.color = kAccent;
    iconStyle.align = TextAlign::Center;
    iconStyle.valign = TextVAlign::Middle;
    iconLabel->setTextStyle(iconStyle);
    iconLabel->setPreferredSize({20.0f, 24.0f});
    headingLayout->add(*iconLabel);

    addLabel(*heading, *headingLayout, title, 15.0f, 650, kText, 24.0f);
    addLabel(*card, *layout, description, 10.5f, 400, kMuted, 26.0f, true);

    for (const CategoryLink& link : links) {
        auto* button = card->addChild<Button>(std::string(link.label) + "   ›");
        button->setStyle(secondaryButtonStyle());
        button->setPreferredSize({1.0f, 30.0f});
        layout->add(*button);
        button->clicked.connect([&app, page = link.page] { app.selectPage(page); });
    }

    // 底部统计行，填满卡片并提示这些条目均可点击。
    // Footer count fills the card and reminds that every row is clickable.
    auto* spacer = card->addChild<Widget>();
    spacer->setPreferredSize({1.0f, 1.0f});
    layout->add(*spacer, 1.0f);
    addLabel(*card,
             *layout,
             std::to_string(links.size()) + " 个示例 · 点击条目进入",
             9.5f,
             500,
             kDim,
             14.0f);
    return card;
}

}  // namespace

void buildOverview(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 第一行：两类主要内容 / First row: the two main content groups.
    auto* row = addRow(page, layout, 300.0f);
    auto* rowLayout = static_cast<StackLayout*>(row->layout());
    addCategoryCard(*row,
                    *rowLayout,
                    ctx.app,
                    u8"\uE7C3",
                    "基础控件",
                    "输入、选择、数值与操作。",
                    {{PageId::Buttons, "按钮"},
                     {PageId::Text, "文本输入"},
                     {PageId::Selection, "选择控件"},
                     {PageId::Values, "数值控件"}},
                    300.0f);
    addCategoryCard(*row,
                    *rowLayout,
                    ctx.app,
                    u8"\uE8A5",
                    "布局与组件",
                    "容器、弹出、组合与媒体。",
                    {{PageId::Layout, "滚动与网格"},
                     {PageId::Popup, "弹出与组合"},
                     {PageId::More, "更多控件"},
                     {PageId::Media, "颜色日期图像"},
                     {PageId::Navigation, "导航"}},
                    300.0f);

    // 第二行：窗口级能力 / Second row: window-level capability.
    auto* windowCard = addCard(page, layout, 132.0f);
    auto* windowLayout = windowCard->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 6.0f, Insets{18.0f, 12.0f, 18.0f, 12.0f});
    addLabel(*windowCard, *windowLayout, "窗口与外观", 15.0f, 650, kText, 22.0f);
    addLabel(*windowCard,
             *windowLayout,
             "DWM 材质、标题栏按钮和窗口行为。",
             10.5f,
             400,
             kMuted,
             20.0f,
             true);
    auto* windowActions = windowCard->addChild<Panel>();
    windowActions->setBackground(Color::transparent());
    windowActions->setPreferredSize({1.0f, 30.0f});
    windowLayout->add(*windowActions);
    auto* windowActionLayout = windowActions->setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 8.0f, Insets{});

    auto* material = windowActions->addChild<Button>("窗口材质   ›");
    material->setStyle(secondaryButtonStyle());
    material->setPreferredSize({1.0f, 30.0f});
    windowActionLayout->add(*material, 1.0f);
    material->clicked.connect([&app = ctx.app] { app.selectPage(PageId::Material); });

    auto* themeDesigner = windowActions->addChild<Button>("主题设计器   ›");
    themeDesigner->setStyle(secondaryButtonStyle());
    themeDesigner->setPreferredSize({1.0f, 30.0f});
    windowActionLayout->add(*themeDesigner, 1.0f);
    themeDesigner->clicked.connect([&app = ctx.app] {
        app.selectPage(PageId::ThemeDesigner);
    });
}
// ===== buttons =====
using namespace crui;

// 页面 builder：标题区由 GalleryApp 统一创建。
// Page builder; the heading is created by GalleryApp.
void buildButtons(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 交互演示卡 / Interactive demo card.
    auto* demo = addCard(page, layout, 160.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 12.0f, Insets{20.0f, 16.0f, 20.0f, 16.0f});
    addLabel(*demo, *demoLayout, "按钮状态", 15.0f, 650, kText, 22.0f);
    auto* row = addRow(*demo, *demoLayout, 42.0f);
    auto* rowLayout = static_cast<StackLayout*>(row->layout());

    auto* primary = row->addChild<Button>("主要按钮");
    primary->setPreferredSize({170.0f, 40.0f});
    rowLayout->add(*primary);

    auto* secondary = row->addChild<Button>("次要按钮");
    secondary->setPreferredSize({170.0f, 40.0f});
    secondary->setStyle(secondaryButtonStyle());
    rowLayout->add(*secondary);

    auto* disabled = row->addChild<Button>("禁用按钮");
    disabled->setPreferredSize({170.0f, 40.0f});
    disabled->setStyle(secondaryButtonStyle());
    disabled->setEnabled(false);
    rowLayout->add(*disabled);

    auto* status = addLabel(*demo, *demoLayout, "点击一个按钮", 11.0f, 500, kMuted, 24.0f);
    // 两个可用按钮共用状态标签；禁用按钮不连接回调。
    // Both enabled buttons share the status label; disabled one has no callback.
    primary->clicked.connect([status] { status->setText("主要按钮被点击"); });
    secondary->clicked.connect([status] { status->setText("次要按钮被点击"); });

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* button = app.button(\"主要按钮\", [] {\n"
                "    // 点击回调\n"
                "});\n\n"
                "button->setEnabled(false); // 禁用",
                150.0f);
}
// ===== text =====
using namespace crui;

// 页面 builder：标题区已由 shell 创建。
// Page builder; the heading already exists.
void buildText(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 基础输入演示 / Basic input demo.
    auto* demo = addCard(page, layout, 260.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 9.0f, Insets{20.0f, 16.0f, 20.0f, 14.0f});

    // 单行输入；提交后同步窗口标题，验证 submitted 信号。
    // Single-line input; submitting mirrors the text into the window title.
    addLabel(*demo, *demoLayout, "单行 TextBox", 12.0f, 600, kAccentSoft, 18.0f);
    auto* nameInput = demo->addChild<TextBox>("CruelUI Gallery");
    nameInput->setStyle(textInputStyle());
    nameInput->setPreferredSize({720.0f, 40.0f});
    demoLayout->add(*nameInput);
    // Enter 提交单行输入时，把内容同步到窗口标题。
    // Enter submits the single-line value into the window title.
    nameInput->submitted.connect([nameInput, &window = ctx.window] {
        window.setTitle(nameInput->text());
    });

    // 多行输入：关闭自动换行以同时演示水平和垂直滚动条。
    // Multiline input; word wrap is off to exercise both scrollbars.
    addLabel(*demo, *demoLayout, "多行 TextEdit", 12.0f, 600, kAccentSoft, 18.0f);
    auto* notes = demo->addChild<TextEdit>(
        "这是一个多行文本输入框。\n"
        "支持中文、选区、剪贴板和 IME。\n"
        "内容超出可视区域时显示右侧垂直滚动条。\n"
        "这一行故意写得很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长很长，用来演示水平滚动条。\n"
        "第六行。\n第七行。\n第八行。");
    notes->setStyle(textInputStyle());
    notes->setWordWrap(false);
    notes->setPreferredSize({720.0f, 88.0f});
    notes->setCaretIndex(0);
    demoLayout->add(*notes);

    // 输入状态：显示 UTF-8 字节数，而不是字符数。
    // Status line reports UTF-8 byte count, not character count.
    auto* status = addLabel(*demo,
                            *demoLayout,
                            "字节数：" + std::to_string(nameInput->text().size()),
                            10.5f,
                            500,
                            kMuted,
                            18.0f);
    nameInput->textChanged.connect([status](const std::string& value) {
        status->setText("字节数：" + std::to_string(value.size()));
    });

    // 组合输入框：编辑器 + 附件/权限/模型选择 + 发送。
    // Composed input: editor + attach/permission/model controls + send.
    auto* composerCard = addCard(page, layout, 180.0f);
    composerCard->setBackground(Color::transparent());
    composerCard->setBorder(Color::transparent(), 0.0f);
    auto* composerLayout = composerCard->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 0.0f, Insets{20.0f, 10.0f, 20.0f, 10.0f});
    auto* composer = composerCard->addChild<ChatComposer>();
    composer->setPreferredSize({720.0f, 140.0f});
    composerLayout->add(*composer);
    // ChatComposer 提交后清空自身，这里只更新状态行。
    // ChatComposer clears itself on submit; update only the status line here.
    composer->submitted.connect([status](const std::string& value) {
        status->setText("发送：" + value);
    });
}
// ===== selection =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildSelection(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 选择控件演示卡 / Selection controls card.
    auto* demo = addCard(page, layout, 180.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 10.0f, Insets{20.0f, 16.0f, 20.0f, 14.0f});

    // 复选框 / Checkbox.
    auto* enabled = demo->addChild<CheckBox>("启用通知", true);
    enabled->setStyle(checkBoxStyle());
    enabled->setPreferredSize({720.0f, 28.0f});
    demoLayout->add(*enabled);

    // 同组单选按钮 / One radio group.
    auto* radioRow = addRow(*demo, *demoLayout, 30.0f);
    auto* radioLayout = static_cast<StackLayout*>(radioRow->layout());
    auto* compact = radioRow->addChild<RadioButton>("紧凑", 1, false);
    auto* comfortable = radioRow->addChild<RadioButton>("舒适", 1, true);
    auto* spacious = radioRow->addChild<RadioButton>("宽松", 1, false);
    for (RadioButton* radio : {compact, comfortable, spacious}) {
        radio->setStyle(radioStyle());
        radio->setPreferredSize({140.0f, 28.0f});
        radioLayout->add(*radio);
    }

    // 开关 / Toggle switch.
    auto* autoUpdate = demo->addChild<ToggleSwitch>("自动更新", false);
    autoUpdate->setStyle(toggleStyle());
    autoUpdate->setPreferredSize({720.0f, 28.0f});
    demoLayout->add(*autoUpdate);

    // 汇总当前状态，任一控件变化都刷新这里。
    // Aggregate current state; any control change refreshes this line.
    auto* status = addLabel(*demo, *demoLayout, "当前：通知开启 / 舒适", 11.0f, 500,
                            kMuted, 22.0f);
    auto refresh = [=] {
        const char* density = comfortable->checked() ? "舒适"
                               : compact->checked()     ? "紧凑"
                                                        : "宽松";
        status->setText(std::string("当前：") +
                        (enabled->checked() ? "通知开启" : "通知关闭") + " / " +
                        density);
    };
    enabled->toggled.connect([=](bool) { refresh(); });
    for (RadioButton* radio : {compact, comfortable, spacious}) {
        radio->toggled.connect([=](bool checked) {
            if (checked) {
                refresh();
            }
        });
    }

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* check = app.checkBox(\"启用通知\", true);\n"
                "auto* radio = app.radio(\"舒适\", 1, true);\n"
                "auto* toggle = app.toggle(\"自动更新\", false);\n\n"
                "radio->toggled.connect([](bool on) { /* ... */ });",
                140.0f);
}
// ===== values =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildValues(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 值与动画演示卡 / Value and motion card.
    auto* demo = addCard(page, layout, 170.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 12.0f, Insets{20.0f, 16.0f, 20.0f, 16.0f});
    // 百分比标签随滑块更新 / Percentage label follows the slider.
    auto* valueLabel = addLabel(*demo, *demoLayout, "强度 65%", 12.0f, 600, kAccentSoft, 20.0f);
    auto* slider = demo->addChild<Slider>(0.65f);
    slider->setStyle(sliderStyle());
    slider->setPreferredSize({720.0f, 32.0f});
    demoLayout->add(*slider);

    // 进度条与滑块共享同一个值 / Progress shares the slider value.
    auto* progress = demo->addChild<ProgressBar>(0.65f);
    progress->setStyle(progressStyle());
    progress->setPreferredSize({720.0f, 16.0f});
    demoLayout->add(*progress);

    // 全局动画开关 / Global animation toggle.
    auto* motionToggle = demo->addChild<ToggleSwitch>(
        "启用全局动画", crui::animationsEnabled());
    motionToggle->setStyle(toggleStyle());
    motionToggle->setPreferredSize({720.0f, 28.0f});
    demoLayout->add(*motionToggle);
    motionToggle->toggled.connect([](bool enabled) { crui::setAnimationsEnabled(enabled); });

    // 滑块值同时驱动进度条和百分比文本。
    // The slider value drives both progress and the percentage label.
    slider->valueChanged.connect([=](float value) {
        progress->setValue(value);
        valueLabel->setText(
            "强度 " + std::to_string(static_cast<int>(value * 100.0f + 0.5f)) + "%");
    });

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* slider = app.slider(0.65f);\n"
                "auto* progress = app.progress(0.65f);\n\n"
                "slider->valueChanged.connect([progress](float value) {\n"
                "    progress->setValue(value);\n"
                "});",
                180.0f);
}
// ===== layout =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildLayout(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 滚动卡片；表单高度大于可视区域。
    // Scroll card; the form is taller than the viewport.
    auto* scrollCard = addCard(page, layout, 360.0f);
    auto* scrollCardLayout = scrollCard->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 0.0f, Insets{20.0f, 14.0f, 20.0f, 14.0f});
    auto* scroll = scrollCard->addChild<ScrollView>();
    scroll->setPreferredSize({720.0f, 330.0f});
    scrollCardLayout->add(*scroll, 1.0f);

    // 表单内容由 GridLayout 负责两列排布。
    // GridLayout lays out the form in two columns.
    auto* form = scroll->setContent<Panel>();
    form->setPreferredSize({700.0f, 520.0f});
    auto* grid = form->setLayout<GridLayout>(2, 9.0f, Insets{12.0f});

    // 八个字段用于产生足够的纵向滚动距离。
    // Eight fields create enough vertical overflow.
    const char* fields[] = {"姓名", "公司", "邮箱", "城市", "职位", "团队", "备注", "主题"};
    for (int row = 0; row < 8; ++row) {
        auto* label = form->addChild<Label>(fields[row], 12.0f, 600);
        label->setColor(kMuted);
        label->setPreferredSize({130.0f, 34.0f});
        grid->add(*label, row, 0);

        auto* input = form->addChild<TextBox>();
        input->setPlaceholder(fields[row]);
        input->setStyle(textInputStyle());
        input->setPreferredSize({460.0f, 34.0f});
        grid->add(*input, row, 1);
    }

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* scroll = panel->addChild<ScrollView>();\n"
                "auto* form = scroll->setContent<Panel>();\n"
                "auto* grid = form->setLayout<GridLayout>(2, 9.0f);\n\n"
                "grid->add(*label, row, 0);\n"
                "grid->add(*input, row, 1);",
                150.0f);
}
// ===== popup =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildPopup(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 下拉与对话框演示卡 / ComboBox and dialog demo card.
    auto* demo = addCard(page, layout, 200.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 12.0f, Insets{20.0f, 16.0f, 20.0f, 16.0f});
    // 密度选择 ComboBox / Density ComboBox.
    addLabel(*demo, *demoLayout, "ComboBox", 12.0f, 600, kAccentSoft, 18.0f);

    auto* combo = demo->addChild<ComboBox>();
    combo->setPlaceholder("选择密度");
    combo->setStyle(ComboBoxStyle{});
    combo->setItems({"紧凑", "舒适", "宽松"});
    combo->setCurrentIndex(1, false);
    combo->setPreferredSize({260.0f, 36.0f});
    demoLayout->add(*combo);

    auto* status = addLabel(*demo, *demoLayout, "当前：舒适", 11.0f, 500, kMuted, 20.0f);
    combo->selectionChanged.connect([combo, status](int index) {
        status->setText("当前：" + combo->items()[static_cast<std::size_t>(index)]);
    });

    // 独立模态对话框 / Independent modal dialog.
    auto* openDialog = demo->addChild<Button>("打开独立对话框");
    openDialog->setPreferredSize({220.0f, 38.0f});
    demoLayout->add(*openDialog);
    // 独立窗口、模态、Acrylic；按钮回调只更新状态行。
    // Independent, modal, Acrylic; the callback only updates the status line.
    openDialog->clicked.connect([window = &ctx.window, status] {
        MessageDialogOptions options;
        options.buttons = DialogButtons::OkCancel;
        options.independentWindow = true;
        options.modal = true;
        options.blur = true;
        MessageDialog::show(
            *window,
            "确认操作",
            "这是一个独立原生窗口对话框，父窗口在关闭前保持禁用。",
            options,
            [status](DialogResult result) {
                status->setText(result == DialogResult::Ok ? "对话框：确定" : "对话框：取消");
            });
    });

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* combo = panel->addChild<ComboBox>();\n"
                "combo->setItems({\"紧凑\", \"舒适\", \"宽松\"});\n\n"
                "MessageDialogOptions options;\n"
                "options.independentWindow = true; // modal\n"
                "options.blur = true;               // Acrylic\n"
                "MessageDialog::show(window, \"确认\", \"继续？\", options,\n"
                "                    [](DialogResult result) { });",
                200.0f);
}
// ===== more =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildMore(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 组合控件演示卡 / Composite controls card.
    auto* demo = addCard(page, layout, 310.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 10.0f, Insets{20.0f, 14.0f, 20.0f, 14.0f});

    // 状态行由菜单、标签页和 SpinBox 共用。
    // Shared status line for menus, tabs, and SpinBox.
    auto* status = addLabel(*demo, *demoLayout, "MenuBar 就绪", 10.5f, 500, kMuted, 18.0f);

    // 页签式水平导航 / Tab-like horizontal navigation.
    auto* tabs = demo->addChild<Navigation>(NavigationOrientation::Horizontal);
    NavigationStyle tabsStyle;
    tabsStyle.background = Color::transparent();
    tabsStyle.indicator = Color::hex(0x243A61);
    tabsStyle.itemHover = Color::hex(0x17233A);
    tabsStyle.text = Color::hex(0x8A9AB7);
    tabsStyle.selectedText = Color::hex(0xEAF1FF);
    tabsStyle.cornerRadius = 8.0f;
    tabsStyle.itemHeight = 30.0f;
    tabsStyle.spacing = 6.0f;
    tabsStyle.horizontalPadding = 14.0f;
    tabsStyle.font.size = 11.0f;
    tabs->setStyle(tabsStyle);
    tabs->setItems({"常规", "高级", "关于"});
    demoLayout->add(*tabs);
    tabs->selectionChanged.connect([status](int index) {
        status->setText(index == 0 ? "导航：常规" : (index == 1 ? "导航：高级" : "导航：关于"));
    });

    // 菜单栏 / Menu bar.
    auto* menuBar = demo->addChild<MenuBar>();
    menuBar->setPreferredSize({720.0f, 32.0f});
    menuBar->addMenu("文件",
                     {
                         {"新建", [status] { status->setText("文件 / 新建"); }},
                         {"", {}, true},
                         {"退出", [] {}},
                     });
    menuBar->addMenu("编辑",
                     {
                         {"撤销", [status] { status->setText("编辑 / 撤销"); }},
                         {"重做", [status] { status->setText("编辑 / 重做"); }},
                     });
    demoLayout->add(*menuBar);

    auto* separator = demo->addChild<Separator>();
    separator->setPreferredSize({720.0f, 1.0f});
    demoLayout->add(*separator);

    // 密码框与数字输入 / Password and numeric input.
    auto* password = demo->addChild<PasswordBox>();
    password->setPlaceholder("密码");
    password->setText("cruelui");
    password->setStyle(textInputStyle());
    password->setPreferredSize({320.0f, 38.0f});
    demoLayout->add(*password);

    auto* spinRow = addRow(*demo, *demoLayout, 40.0f);
    auto* spinRowLayout = static_cast<StackLayout*>(spinRow->layout());
    auto* spin = spinRow->addChild<SpinBox>(3, 0, 10, 1);
    spin->setStyle(SpinBoxStyle{});
    spin->setPreferredSize({150.0f, 36.0f});
    spinRowLayout->add(*spin);
    auto* spinStatus = addLabel(*spinRow, *spinRowLayout, "数量：3", 11.0f, 500, kMuted, 20.0f);
    spin->valueChanged.connect([spinStatus](int value) {
        spinStatus->setText("数量：" + std::to_string(value));
    });

    // 覆盖层与涟漪反馈 / Overlays and ripple feedback.
    auto* overlayRow = addRow(*demo, *demoLayout, 38.0f);
    auto* overlayLayout = static_cast<StackLayout*>(overlayRow->layout());
    auto* toastButton = overlayRow->addChild<Button>("显示 Toast");
    toastButton->setPreferredSize({150.0f, 36.0f});
    toastButton->setStyle(secondaryButtonStyle());
    toastButton->setTooltip("在窗口右下角显示成功提示");
    overlayLayout->add(*toastButton);
    toastButton->clicked.connect([&window = ctx.window] {
        Toast::show(window, "操作已完成", 2.4f, ToastKind::Success);
    });

    auto* tooltipButton = overlayRow->addChild<Button>("显示 Tooltip");
    tooltipButton->setPreferredSize({160.0f, 36.0f});
    tooltipButton->setStyle(secondaryButtonStyle());
    overlayLayout->add(*tooltipButton);
    tooltipButton->clicked.connect([&window = ctx.window] {
        Tooltip::show(window, "这是一个非阻塞 Tooltip", {480.0f, 440.0f});
    });

    bool rippleAlternate = false;
    auto* rippleButton = overlayRow->addChild<Button>("涟漪重绘");
    rippleButton->setPreferredSize({132.0f, 36.0f});
    rippleButton->setStyle(secondaryButtonStyle());
    overlayLayout->add(*rippleButton);
    // 点击后从卡片中部扩散并切换底色。
    // Ripple from the card center and toggle its background color.
    rippleButton->clicked.connect([demo, &rippleAlternate] {
        rippleAlternate = !rippleAlternate;
        const Color target = rippleAlternate ? Color::hex(0x172A46) : kCard;
        RippleReveal::play(*demo,
                           {demo->width() * 0.5f, 34.0f},
                           [demo, target] { demo->setBackground(target); });
    });

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* menu = panel->addChild<MenuBar>();\n"
                "menu->addMenu(\"文件\", {{ \"新建\", []{} }});\n\n"
                "auto* password = panel->addChild<PasswordBox>();\n"
                "auto* spin = panel->addChild<SpinBox>(3, 0, 10);",
                120.0f);
}
// ===== media =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildMedia(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 媒体控件演示卡 / Media controls card.
    auto* demo = addCard(page, layout, 250.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 12.0f, Insets{20.0f, 16.0f, 20.0f, 16.0f});

    // 颜色选择 / Color picker.
    auto* colorRow = addRow(*demo, *demoLayout, 38.0f);
    auto* colorRowLayout = static_cast<StackLayout*>(colorRow->layout());
    auto* color = colorRow->addChild<ColorPicker>(Color::hex(0x5B8CFF));
    color->setName("colorpicker");
    color->setStyle(ColorPickerStyle{});
    color->setPreferredSize({220.0f, 36.0f});
    colorRowLayout->add(*color);
    auto* colorStatus = addLabel(*colorRow, *colorRowLayout, "颜色：#5B8CFF", 11.0f, 500,
                                 kMuted, 20.0f);
    // 选择颜色后格式化为 #RRGGBB。
    // Format the picked color as #RRGGBB.
    color->colorChanged.connect([colorStatus](Color selected) {
        const int r = static_cast<int>(selected.r * 255.0f + 0.5f);
        const int g = static_cast<int>(selected.g * 255.0f + 0.5f);
        const int b = static_cast<int>(selected.b * 255.0f + 0.5f);
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "颜色：#%02X%02X%02X", r, g, b);
        colorStatus->setText(buffer);
    });

    // 日期选择 / Date picker.
    auto* dateRow = addRow(*demo, *demoLayout, 38.0f);
    auto* dateRowLayout = static_cast<StackLayout*>(dateRow->layout());
    auto* date = dateRow->addChild<DatePicker>(CalendarDate{2026, 11, 27});
    date->setName("datepicker");
    date->setStyle(DatePickerStyle{});
    date->setPreferredSize({220.0f, 36.0f});
    dateRowLayout->add(*date);
    auto* dateStatus = addLabel(*dateRow, *dateRowLayout, "日期：2026-11-27", 11.0f, 500,
                                kMuted, 20.0f);
    // 日期回调格式化为 YYYY-MM-DD。
    // Format the selected date as YYYY-MM-DD.
    date->dateChanged.connect([dateStatus](CalendarDate selected) {
        char buffer[32];
        std::snprintf(buffer,
                      sizeof(buffer),
                      "日期：%04d-%02d-%02d",
                      selected.year,
                      selected.month,
                      selected.day);
        dateStatus->setText(buffer);
    });

    // WIC 图像加载 / WIC image loading.
    auto* imageRow = addRow(*demo, *demoLayout, 100.0f);
    auto* imageRowLayout = static_cast<StackLayout*>(imageRow->layout());
    auto* image = imageRow->addChild<Image>("assets/crui_preview.png");
    image->setPreferredSize({100.0f, 100.0f});
    imageRowLayout->add(*image);
    auto* imageStatus = addLabel(*imageRow,
                                 *imageRowLayout,
                                 "Image：WIC 支持 PNG / JPEG / ICO",
                                 11.0f,
                                 500,
                                 kMuted,
                                 18.0f);
    (void)imageStatus;

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* color = panel->addChild<ColorPicker>();\n"
                "color->colorChanged.connect([](Color c) {});\n\n"
                "auto* date = panel->addChild<DatePicker>();\n"
                "date->setDate({2026, 11, 27});\n\n"
                "auto* image = panel->addChild<Image>(\"assets/logo.png\");",
                180.0f);
}
// ===== navigation =====
using namespace crui;

// 页面 builder：标题区由 shell 提供。
// Page builder; heading is provided by the shell.
void buildNavigation(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;

    // 导航演示卡 / Navigation demo card.
    auto* demo = addCard(page, layout, 270.0f);
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 10.0f, Insets{20.0f, 14.0f, 20.0f, 14.0f});

    // 顶部水平导航 / Horizontal navigation on top.
    auto* horizontalNav = demo->addChild<Navigation>(NavigationOrientation::Horizontal);
    NavigationStyle horizontalStyle;
    horizontalStyle.background = Color::transparent();
    horizontalStyle.indicator = Color::hex(0x243A61);
    horizontalStyle.itemHover = Color::hex(0x17233A);
    horizontalStyle.text = Color::hex(0x8A9AB7);
    horizontalStyle.selectedText = Color::hex(0xEAF1FF);
    horizontalStyle.cornerRadius = 8.0f;
    horizontalStyle.itemHeight = 32.0f;
    horizontalStyle.spacing = 6.0f;
    horizontalStyle.horizontalPadding = 20.0f;
    horizontalStyle.font.size = 11.0f;
    horizontalNav->setStyle(horizontalStyle);
    horizontalNav->setItems({"设计", "开发", "测试", "发布"});
    demoLayout->add(*horizontalNav);

    auto* horizontalStatus = addLabel(*demo, *demoLayout, "水平导航：设计", 11.0f, 500,
                                      kMuted, 18.0f);
    // 两套导航各自维护状态文本，互不影响。
    // Each navigation updates its own status line independently.
    horizontalNav->selectionChanged.connect([horizontalStatus](int index) {
        const char* labels[] = {"设计", "开发", "测试", "发布"};
        horizontalStatus->setText(std::string("水平导航：") + labels[index]);
    });

    // 底部垂直导航 + 折叠控制 / Vertical navigation and collapse control.
    auto* navigationRow = addRow(*demo, *demoLayout, 150.0f);
    auto* navigationRowLayout = static_cast<StackLayout*>(navigationRow->layout());

    auto* verticalNav = navigationRow->addChild<Navigation>(NavigationOrientation::Vertical);
    NavigationStyle verticalStyle = horizontalStyle;
    verticalStyle.indicator = kAccent;
    verticalStyle.itemHeight = 32.0f;
    verticalStyle.spacing = 6.0f;
    verticalStyle.minWidth = 180.0f;
    verticalStyle.collapsedWidth = 56.0f;
    verticalStyle.font.weight = 600;
    verticalStyle.iconFont.family = "Segoe MDL2 Assets";
    verticalStyle.iconFont.size = 15.0f;
    verticalStyle.itemPadding = 14.0f;
    verticalNav->setStyle(verticalStyle);
    verticalNav->setEntries({
        {u8"基础", u8"\uE80F"},
        {u8"进阶", u8"\uE7C3"},
        {u8"高级", u8"\uE9E9"},
    });
    navigationRowLayout->add(*verticalNav);

    auto* collapseHost = navigationRow->addChild<Panel>();
    collapseHost->setBackground(Color::transparent());
    collapseHost->setPreferredSize({64.0f, 32.0f});
    collapseHost->setLayout<StackLayout>(StackLayout::Direction::Vertical, 0.0f);
    navigationRowLayout->add(*collapseHost);

    auto* collapseButton = collapseHost->addChild<Button>("折叠");
    collapseButton->setStyle(secondaryButtonStyle());
    collapseButton->setPreferredSize({64.0f, 32.0f});
    static_cast<StackLayout*>(collapseHost->layout())->add(*collapseButton);
    // 垂直导航折叠时只显示图标，按钮文案同步切换。
    // Collapsing the vertical nav shows icons only and flips the button label.
    collapseButton->clicked.connect([verticalNav, collapseButton] {
        verticalNav->setCollapsed(!verticalNav->collapsed());
        collapseButton->setText(verticalNav->collapsed() ? "展开" : "折叠");
    });

    auto* verticalStatus = addLabel(*navigationRow,
                                    *navigationRowLayout,
                                    "垂直导航：基础",
                                    11.0f,
                                    500,
                                    kMuted,
                                    20.0f,
                                    true);
    verticalNav->selectionChanged.connect([verticalStatus](int index) {
        const char* labels[] = {"基础", "进阶", "高级"};
        verticalStatus->setText(std::string("垂直导航：") + labels[index]);
    });

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "auto* nav = panel->addChild<Navigation>(\n"
                "    NavigationOrientation::Horizontal);\n"
                "nav->setItems({\"设计\", \"开发\", \"测试\"});\n"
                "nav->selectionChanged.connect([](int index) {});",
                140.0f);
}
// ===== material =====
using namespace crui;

// 页面 builder：标题区由 shell 提供；直接操作 Window 级 API。
// Page builder; heading is provided by the shell and Window APIs are used directly.
void buildMaterial(PageContext& ctx) {
    auto& page = ctx.page;
    auto& layout = ctx.layout;
    Window& window = ctx.window;

    // 半透明演示卡，便于观察背景材质。
    // Translucent demo card so the backdrop remains visible.
    auto* demo = addCard(page, layout, 290.0f);
    demo->setBackground(Color::hex(0x101A2C).withAlpha(0.72f));
    auto* demoLayout = demo->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 12.0f, Insets{20.0f, 18.0f, 20.0f, 18.0f});
    auto* status = addLabel(*demo, *demoLayout, "当前材质：无", 12.0f, 600, kText, 20.0f);

    // 材质切换按钮 / Backdrop material buttons.
    auto* materialRow = addRow(*demo, *demoLayout, 38.0f);
    auto* materialRowLayout = static_cast<StackLayout*>(materialRow->layout());
    auto addMaterial = [&](const char* text, BackdropMaterial material, const char* name) {
        auto* button = materialRow->addChild<Button>(text);
        button->setStyle(secondaryButtonStyle());
        button->setPreferredSize({120.0f, 36.0f});
        materialRowLayout->add(*button);
        button->clicked.connect([&window, status, material, name] {
            window.setBackdropMaterial(material);
            window.invalidate();
            status->setText(std::string("当前材质：") + name);
        });
    };
    // 四个材质按钮共用一个状态标签。
    // Four material buttons share one status label.
    addMaterial("无", BackdropMaterial::None, "无");
    addMaterial("Acrylic", BackdropMaterial::Acrylic, "Acrylic");
    addMaterial("Mica", BackdropMaterial::Mica, "Mica");
    addMaterial("Mica Alt", BackdropMaterial::MicaAlt, "Mica Alt");

    addLabel(*demo,
             *demoLayout,
             "Acrylic：半透明模糊背景。Mica：桌面壁纸色调。Mica Alt：更适合标签页。",
             10.5f,
             400,
             kMuted,
             36.0f,
             true);

    // 标题栏按钮显隐 / Caption button visibility.
    auto* windowButtons = addRow(*demo, *demoLayout, 30.0f);
    auto* windowButtonsLayout = static_cast<StackLayout*>(windowButtons->layout());
    auto addWindowCheck = [&](const char* text, bool checked,
                              std::function<void(bool)> callback) {
        auto* check = windowButtons->addChild<CheckBox>(text, checked);
        check->setStyle(checkBoxStyle());
        check->setPreferredSize({150.0f, 28.0f});
        windowButtonsLayout->add(*check);
        check->toggled.connect(std::move(callback));
    };
    // 标题栏按钮显隐 / Caption button visibility.
    addWindowCheck("最小化按钮", true, [&window](bool on) {
        window.setCaptionButtonVisible(CaptionButton::Minimize, on);
    });
    addWindowCheck("最大化按钮", true, [&window](bool on) {
        window.setCaptionButtonVisible(CaptionButton::Maximize, on);
    });
    addWindowCheck("关闭按钮", true, [&window](bool on) {
        window.setCaptionButtonVisible(CaptionButton::Close, on);
    });
    addWindowCheck("主题按钮", true, [&window](bool on) {
        window.setCaptionButtonVisible(CaptionButton::Theme, on);
    });

    // 窗口行为开关 / Window behavior switches.
    auto* windowBehavior = addRow(*demo, *demoLayout, 30.0f);
    auto* windowBehaviorLayout = static_cast<StackLayout*>(windowBehavior->layout());
    // 窗口行为：锁定尺寸、关闭到托盘、焦点环。
    // Window behavior: size lock, close-to-tray, focus ring.
    auto* lockCheck = windowBehavior->addChild<CheckBox>("锁定窗口尺寸", false);
    lockCheck->setStyle(checkBoxStyle());
    lockCheck->setPreferredSize({150.0f, 28.0f});
    windowBehaviorLayout->add(*lockCheck);
    lockCheck->toggled.connect([&window](bool on) { window.setSizeLocked(on); });

    auto* closeToTray = windowBehavior->addChild<CheckBox>("关闭到托盘", false);
    closeToTray->setStyle(checkBoxStyle());
    closeToTray->setPreferredSize({150.0f, 28.0f});
    windowBehaviorLayout->add(*closeToTray);
    closeToTray->toggled.connect([&window](bool on) { window.setCloseToTray(on); });

    auto* focusRingCheck = windowBehavior->addChild<CheckBox>("显示焦点环", true);
    focusRingCheck->setStyle(checkBoxStyle());
    focusRingCheck->setPreferredSize({150.0f, 28.0f});
    windowBehaviorLayout->add(*focusRingCheck);
    focusRingCheck->toggled.connect([&window](bool on) {
        setFocusRingsEnabled(on);
        window.invalidate();
    });

    addLabel(*demo,
             *demoLayout,
             "托盘图标已启用：左键切换窗口显示，右键打开菜单。",
             10.5f,
             400,
             kMuted,
             20.0f);

    // 代码片段卡 / Code snippet card.
    addCodeCard(page,
                layout,
                "window.setBackdropMaterial(BackdropMaterial::Acrylic);\n"
                "window.setBackdropMaterial(BackdropMaterial::Mica);\n"
                "window.setBackdropMaterial(BackdropMaterial::None);",
                110.0f);
}


// ===== theme designer =====

// 颜色字段表：名称、生成代码中的字段名和 ThemeColors 成员指针。
// Color field table: label, generated member name, and ThemeColors member.
struct ThemeField {
    const char* label;
    const char* codeName;
    Color ThemeColors::*member;
};

const ThemeField kThemeFields[] = {
    {"窗口", "window", &ThemeColors::window},
    {"侧栏", "sidebar", &ThemeColors::sidebar},
    {"表面", "surface", &ThemeColors::surface},
    {"次表面", "surfaceAlt", &ThemeColors::surfaceAlt},
    {"边框", "border", &ThemeColors::border},
    {"正文", "text", &ThemeColors::text},
    {"次要文字", "textMuted", &ThemeColors::textMuted},
    {"悬停", "hover", &ThemeColors::hover},
    {"选中", "selected", &ThemeColors::selected},
    {"强调", "accent", &ThemeColors::accent},
    {"强调浅色", "accentSoft", &ThemeColors::accentSoft},
    {"危险", "danger", &ThemeColors::danger},
    {"成功", "success", &ThemeColors::success},
};

// 形状字段表 / Shape field table.
struct ShapeField {
    const char* label;
    const char* codeName;
    float ThemeShape::*member;
    int minimum;
    int maximum;
};

const ShapeField kShapeFields[] = {
    {"卡片圆角", "cardRadius", &ThemeShape::cardRadius, 0, 32},
    {"控件圆角", "controlRadius", &ThemeShape::controlRadius, 0, 20},
    {"小圆角", "smallRadius", &ThemeShape::smallRadius, 0, 16},
    {"边框粗细", "borderWidth", &ThemeShape::borderWidth, 1, 4},
    {"标题栏高度", "titleBarHeight", &ThemeShape::titleBarHeight, 36, 64},
};


// 主题预览：完全使用 ThemeColors，不依赖 Gallery 的固定调色板。
// Theme preview: paints exclusively from ThemeColors instead of Gallery's fixed palette.
class ThemePreview final : public Widget {
public:
    ThemePreview() {
        setPreferredSize({320.0f, 300.0f});
        setClipToBounds(true);
        colors_ = Theme::colors();
        shape_ = Theme::shape();
    }

    void setColors(const ThemeColors& colors) {
        colors_ = colors;
        invalidate();
    }

    void setShape(const ThemeShape& shape) {
        shape_ = shape;
        invalidate();
    }

    void onPaint(Painter& painter) override {
        const ThemeColors& c = colors_;
        painter.save();
        const float cardRadius = shape_.cardRadius;
        const float controlRadius = shape_.controlRadius;
        const float smallRadius = shape_.smallRadius;

        painter.fillRoundRect({0.0f, 0.0f, width(), height()}, cardRadius, c.window);

        // 侧栏 / Sidebar.
        painter.fillRect({0.0f, 0.0f, width() * 0.27f, height()}, c.sidebar);

        // 选中项 / Selected rail item.
        painter.fillRoundRect({10.0f, 24.0f, width() * 0.21f, 24.0f},
                              smallRadius, c.selected);

        // 主卡片 / Main surface card.
        const Rect card{width() * 0.32f, 18.0f, width() * 0.60f, height() - 36.0f};
        painter.fillRoundRect(card, cardRadius, c.surface);
        painter.strokeRoundRect(card, cardRadius, c.border, shape_.borderWidth);

        TextStyle title;
        title.font.size = 13.0f;
        title.font.weight = 650;
        title.color = c.text;
        title.valign = TextVAlign::Top;
        painter.drawText("自定义主题", {card.x + 14.0f, card.y + 12.0f,
                                      card.width - 28.0f, 20.0f}, title);

        TextStyle body;
        body.font.size = 10.0f;
        body.color = c.textMuted;
        body.valign = TextVAlign::Top;
        painter.drawText("Surface / Text / Border / Accent",
                         {card.x + 14.0f, card.y + 38.0f, card.width - 28.0f, 18.0f},
                         body);

        // 强调按钮 / Accent button.
        const Rect button{card.x + 14.0f, card.y + 70.0f, card.width - 28.0f, 30.0f};
        painter.fillRoundRect(button, controlRadius, c.accent);
        TextStyle buttonText = title;
        buttonText.font.size = 10.5f;
        buttonText.color = Color::white();
        buttonText.valign = TextVAlign::Middle;
        buttonText.align = TextAlign::Center;
        painter.drawText("应用主题", button, buttonText);

        // 悬停/选中/危险/成功色块 / Hover, selected, danger, success swatches.
        painter.fillRoundRect({card.x + 14.0f, card.y + 116.0f, 64.0f, 22.0f},
                              smallRadius, c.hover);
        painter.fillRoundRect({card.x + 86.0f, card.y + 116.0f, 64.0f, 22.0f},
                              smallRadius, c.selected);
        painter.fillCircle({card.x + card.width - 52.0f, card.y + 127.0f}, 9.0f, c.danger);
        painter.fillCircle({card.x + card.width - 24.0f, card.y + 127.0f}, 9.0f, c.success);

        TextStyle footer;
        footer.font.size = 9.0f;
        footer.color = c.textMuted;
        footer.valign = TextVAlign::Bottom;
        painter.drawText("Live ThemeColors preview",
                         {card.x + 14.0f, card.y + card.height - 30.0f,
                          card.width - 28.0f, 18.0f},
                         footer);

        painter.restore();
    }

private:
    ThemeColors colors_;
    ThemeShape shape_;
};

std::string themeHex(Color color) {
    char buffer[8];
    std::snprintf(buffer,
                  sizeof(buffer),
                  "%02X%02X%02X",
                  static_cast<int>(color.r * 255.0f + 0.5f),
                  static_cast<int>(color.g * 255.0f + 0.5f),
                  static_cast<int>(color.b * 255.0f + 0.5f));
    return buffer;
}

std::string themeCode(const ThemeColors& colors, const ThemeShape& shape) {
    std::string code = "crui::ThemeColors colors;\n";
    for (const ThemeField& field : kThemeFields) {
        code += "colors.";
        code += field.codeName;
        code += " = crui::Color::hex(0x";
        code += themeHex(colors.*field.member);
        code += ");\n";
    }
    code += "\ncrui::ThemeShape shape;\n";
    for (const ShapeField& field : kShapeFields) {
        code += "shape.";
        code += field.codeName;
        code += " = ";
        code += std::to_string(static_cast<int>(shape.*field.member + 0.5f)) + ".0f;\n";
    }
    code += "\ncrui::Theme::setColors(colors);\n";
    code += "crui::Theme::setShape(shape);\n";
    return code;
}

struct ThemeEditorState {
    ThemeColors colors;
    ThemeColors defaults;
    ThemeShape shape;
    ThemeShape defaultShape;
    ThemePreview* preview = nullptr;
    TextEdit* code = nullptr;
    Label* status = nullptr;
    std::vector<ColorPicker*> pickers;
    std::vector<SpinBox*> spins;
};


void buildThemeDesigner(PageContext& ctx) {
    // 页面内容放进 ScrollView，给颜色/形状编辑器和预览更多呼吸空间。
    // Put the page body in a ScrollView so the editor and preview can breathe.
    auto& shellLayout = ctx.layout;
    auto* scroll = ctx.page.addChild<ScrollView>();
    scroll->setPreferredSize({1.0f, 1.0f});
    shellLayout.add(*scroll, 1.0f);

    auto* pageHost = scroll->setContent<Panel>();
    pageHost->setBackground(Color::transparent());
    pageHost->setAutoHeight(true);
    auto* bodyLayout = pageHost->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 16.0f, Insets{});
    auto& page = *pageHost;
    auto& layout = *bodyLayout;

    auto state = std::make_shared<ThemeEditorState>();
    state->colors = Theme::colors();
    state->defaults = state->colors;
    state->shape = Theme::shape();
    state->defaultShape = state->shape;

    auto refresh = [state] {
        if (state->preview != nullptr) {
            state->preview->setColors(state->colors);
            state->preview->setShape(state->shape);
        }
        if (state->code != nullptr) {
            state->code->setText(themeCode(state->colors, state->shape), false);
        }
        if (state->status != nullptr) {
            state->status->setText("预览已更新");
        }
    };

    // 编辑区与预览区并排 / Editor and preview side by side.
    auto* row = addRow(page, layout, 430.0f);
    auto* rowLayout = static_cast<StackLayout*>(row->layout());

    auto* editor = row->addChild<Panel>();
    editor->setBackground(kCard);
    editor->setBorder(kBorder, 1.0f);
    editor->setCornerRadius(14.0f);
    rowLayout->add(*editor, 1.55f);

    auto* previewCard = row->addChild<Panel>();
    previewCard->setBackground(kCard);
    previewCard->setBorder(kBorder, 1.0f);
    previewCard->setCornerRadius(14.0f);
    rowLayout->add(*previewCard, 1.0f);

    auto* editorLayout = editor->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 8.0f, Insets{16.0f, 14.0f, 16.0f, 14.0f});
    addLabel(*editor, *editorLayout, "主题定义", 15.0f, 650, kText, 22.0f);
    addLabel(*editor,
             *editorLayout,
             "颜色 token 与圆角/边框 token 共用同一份配置。",
             9.5f,
             400,
             kMuted,
             18.0f,
             true);

    // 颜色 / 形状两个分页共享编辑器高度，避免页面过长。
    // Color and shape tabs share one editor height to keep the page compact.
    auto* tabs = editor->addChild<Navigation>(NavigationOrientation::Horizontal);
    NavigationStyle tabStyle;
    tabStyle.background = Color::transparent();
    tabStyle.trackBackground = Color::transparent();
    tabStyle.trackBorder = Color::transparent();
    tabStyle.trackBorderWidth = 0.0f;
    tabStyle.indicator = kAccent;
    tabStyle.itemHover = Color::hex(0x17233A);
    tabStyle.text = kMuted;
    tabStyle.selectedText = kText;
    tabStyle.cornerRadius = 6.0f;
    tabStyle.itemHeight = 28.0f;
    tabStyle.spacing = 4.0f;
    tabStyle.horizontalPadding = 10.0f;
    tabStyle.font.size = 10.5f;
    tabs->setStyle(tabStyle);
    tabs->setItems({"颜色", "形状"});
    tabs->setSelectedIndex(0, false);
    tabs->setPreferredSize({1.0f, 28.0f});
    editorLayout->add(*tabs);

    auto* contentHost = editor->addChild<Panel>();
    contentHost->setBackground(Color::transparent());
    editorLayout->add(*contentHost, 1.0f);
    auto* contentLayout = contentHost->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 0.0f, Insets{});

    auto* colorHost = contentHost->addChild<Panel>();
    colorHost->setBackground(Color::transparent());
    contentLayout->add(*colorHost, 1.0f);
    auto* colorGrid = colorHost->setLayout<GridLayout>(2, 5.0f, Insets{});

    for (std::size_t i = 0; i < std::size(kThemeFields); ++i) {
        const ThemeField& field = kThemeFields[i];
        auto* cell = colorHost->addChild<Panel>();
        cell->setBackground(Color::transparent());
        cell->setPreferredSize({1.0f, 30.0f});
        colorGrid->add(*cell, static_cast<int>(i / 2), static_cast<int>(i % 2));

        auto* cellLayout = cell->setLayout<StackLayout>(
            StackLayout::Direction::Horizontal, 6.0f, Insets{});
        auto* name = cell->addChild<Label>(field.label, 10.0f, 500);
        name->setColor(kMuted);
        name->setPreferredSize({64.0f, 22.0f});
        cellLayout->add(*name);

        auto* picker = cell->addChild<ColorPicker>(state->colors.*field.member);
        ColorPickerStyle pickerStyle;
        pickerStyle.font.size = 10.5f;
        picker->setStyle(pickerStyle);
        picker->setPreferredSize({1.0f, 26.0f});
        cellLayout->add(*picker, 1.0f);
        state->pickers.push_back(picker);

        picker->colorChanged.connect(
            [state, member = field.member, refresh](Color color) {
                state->colors.*member = color;
                refresh();
                if (state->status != nullptr) {
                    state->status->setText("预览已更新 · 不会自动应用");
                }
            });
    }

    auto* shapeHost = contentHost->addChild<Panel>();
    shapeHost->setBackground(Color::transparent());
    shapeHost->setVisible(false);
    contentLayout->add(*shapeHost, 1.0f);
    auto* shapeGrid = shapeHost->setLayout<GridLayout>(2, 5.0f, Insets{});

    for (std::size_t i = 0; i < std::size(kShapeFields); ++i) {
        const ShapeField& field = kShapeFields[i];
        auto* cell = shapeHost->addChild<Panel>();
        cell->setBackground(Color::transparent());
        cell->setPreferredSize({1.0f, 32.0f});
        shapeGrid->add(*cell, static_cast<int>(i / 2), static_cast<int>(i % 2));

        auto* cellLayout = cell->setLayout<StackLayout>(
            StackLayout::Direction::Horizontal, 6.0f, Insets{});
        auto* name = cell->addChild<Label>(field.label, 10.0f, 500);
        name->setColor(kMuted);
        name->setPreferredSize({72.0f, 24.0f});
        cellLayout->add(*name);

        auto* spin = cell->addChild<SpinBox>(
            static_cast<int>(state->shape.*field.member + 0.5f),
            field.minimum,
            field.maximum,
            1);
        SpinBoxStyle spinStyle;
        spinStyle.font.size = 10.5f;
        spin->setStyle(spinStyle);
        spin->setPreferredSize({1.0f, 26.0f});
        cellLayout->add(*spin, 1.0f);
        state->spins.push_back(spin);

        spin->valueChanged.connect(
            [state, member = field.member, refresh](int value) {
                state->shape.*member = static_cast<float>(value);
                refresh();
                if (state->status != nullptr) {
                    state->status->setText("预览已更新 · 不会自动应用");
                }
            });
    }

    tabs->selectionChanged.connect([colorHost, shapeHost](int index) {
        colorHost->setVisible(index == 0);
        shapeHost->setVisible(index == 1);
    });

    auto* actions = editor->addChild<Panel>();
    actions->setBackground(Color::transparent());
    actions->setPreferredSize({1.0f, 30.0f});
    editorLayout->add(*actions);
    auto* actionLayout = actions->setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 8.0f, Insets{});

    auto* apply = actions->addChild<Button>("应用");
    apply->setStyle(secondaryButtonStyle());
    apply->setPreferredSize({86.0f, 30.0f});
    actionLayout->add(*apply);

    auto* restore = actions->addChild<Button>("恢复默认");
    restore->setStyle(secondaryButtonStyle());
    restore->setPreferredSize({100.0f, 30.0f});
    actionLayout->add(*restore);

    auto* status = actions->addChild<Label>("预览实时更新 · 不会自动应用", 9.5f, 500);
    status->setColor(kDim);
    status->setPreferredSize({160.0f, 20.0f});
    actionLayout->add(*status, 1.0f);
    state->status = status;

    auto* previewLayout = previewCard->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 8.0f, Insets{16.0f, 14.0f, 16.0f, 14.0f});
    addLabel(*previewCard, *previewLayout, "预览", 15.0f, 650, kText, 22.0f);
    addLabel(*previewCard,
             *previewLayout,
             "颜色与形状直接来自左侧定义。",
             9.5f,
             400,
             kMuted,
             18.0f,
             true);
    auto* preview = previewCard->addChild<ThemePreview>();
    previewLayout->add(*preview, 1.0f);
    state->preview = preview;
    preview->setShape(state->shape);

    auto* codeEditor = addCodeCard(page, layout, "", 210.0f);
    state->code = codeEditor;
    codeEditor->setText(themeCode(state->colors, state->shape), false);

    auto applyTheme = [state, &window = ctx.window] {
        Theme::setColors(state->colors);
        Theme::setShape(state->shape);
        window.setBackground(state->colors.window);
        window.setTitleBarHeight(state->shape.titleBarHeight);
        const Color& w = state->colors.window;
        const float luminance = 0.2126f * w.r + 0.7152f * w.g + 0.0722f * w.b;
        window.setDarkTitleBar(luminance < 0.55f);
        window.invalidate();
        if (state->status != nullptr) {
            state->status->setText("已应用颜色与形状");
        }
    };

    apply->clicked.connect(applyTheme);
    restore->clicked.connect([state, refresh, applyTheme] {
        state->colors = state->defaults;
        state->shape = state->defaultShape;
        for (std::size_t i = 0; i < std::size(state->pickers); ++i) {
            state->pickers[i]->setColor(state->colors.*kThemeFields[i].member, false);
        }
        for (std::size_t i = 0; i < std::size(state->spins); ++i) {
            state->spins[i]->setValue(
                static_cast<int>(state->shape.*kShapeFields[i].member + 0.5f),
                false);
        }
        refresh();
        applyTheme();
        if (state->status != nullptr) {
            state->status->setText("已恢复默认");
        }
    });
}

// ===== page registry =====

const std::vector<PageSpec>& pageSpecs() {
    // 顺序与 Navigation 顺序一致；新增页面通常只需要在这里加一项。
    // Order matches the Navigation; adding a page usually means adding one entry.
    static const std::vector<PageSpec> specs = {
        // 入口与总览 / Entry and overview.
        {PageId::Overview,
         PageGroup::Start,
         u8"概览",
         u8"\uE80F",
         u8"CRUELUI / GALLERY",
         u8"一个窗口，多种控件。",
         u8"WinUI Gallery 风格的控件展示。点击卡片或左侧导航查看示例。",
         buildOverview},
        // 基础控件 / Basic controls.
        {PageId::Buttons,
         PageGroup::Controls,
         u8"按钮",
         u8"\uE7C3",
         u8"CONTROLS / BUTTON",
         u8"按钮 Button",
         u8"不同样式、禁用态和点击反馈。",
         buildButtons},
        // 文本、选择与数值 / Text, selection, and value controls.
        {PageId::Text,
         PageGroup::Controls,
         u8"文本输入",
         u8"\uE70F",
         u8"CONTROLS / TEXT",
         u8"文本输入 TextBox / TextEdit",
         u8"单行和多行输入，支持选区、剪贴板和 IME。",
         buildText},
        {PageId::Selection,
         PageGroup::Controls,
         u8"选择控件",
         u8"\uE73A",
         u8"CONTROLS / SELECTION",
         u8"选择控件",
         u8"CheckBox、RadioButton 和 ToggleSwitch 的实时状态。",
         buildSelection},
        {PageId::Values,
         PageGroup::Controls,
         u8"数值控件",
         u8"\uE9E9",
         u8"CONTROLS / VALUE",
         u8"数值控件",
         u8"Slider 的值直接驱动 ProgressBar，并显示百分比。",
         buildValues},
        // 布局与容器 / Layout and containers.
        {PageId::Layout,
         PageGroup::Components,
         u8"滚动与网格",
         u8"\uE8A5",
         u8"LAYOUT / SCROLL",
         u8"滚动与网格",
         u8"ScrollView 包装一个 GridLayout 表单；内容超出时滚轮或滚动条可用。",
         buildLayout},
        // 组合组件与媒体 / Composite components and media.
        {PageId::Popup,
         PageGroup::Components,
         u8"弹出与组合",
         u8"\uE8A7",
         u8"COMPONENTS / OVERLAY",
         u8"弹出与组合",
         u8"ComboBox 使用 Popup；MessageDialog 可切换窗口内 overlay 或独立原生窗口。",
         buildPopup},
        {PageId::More,
         PageGroup::Components,
         u8"更多控件",
         u8"\uE712",
         u8"COMPONENTS / MORE",
         u8"更多控件",
         u8"MenuBar、PasswordBox、SpinBox 和 Separator。",
         buildMore},
        {PageId::Media,
         PageGroup::Components,
         u8"颜色日期图像",
         u8"\uE790",
         u8"COMPONENTS / COLOR + MEDIA",
         u8"颜色、日期与图像",
         u8"ColorPicker、DatePicker 和 WIC 文件图片。",
         buildMedia},
        {PageId::Navigation,
         PageGroup::Components,
         u8"导航",
         u8"\uE700",
         u8"COMPONENTS / NAVIGATION",
         u8"导航组件",
         u8"水平与垂直导航共享圆角滑动指示器。",
         buildNavigation},
        // 窗口级能力 / Window-level features.
        {PageId::Material,
         PageGroup::Window,
         u8"材质",
         u8"\uE713",
         u8"WINDOW / BACKDROP",
         u8"窗口材质",
         u8"DWM Acrylic / Mica，透明客户区由 DirectComposition 提供。",
         buildMaterial},
        {PageId::ThemeDesigner,
         PageGroup::Window,
         u8"主题设计器",
         u8"\uE7B8",
         u8"WINDOW / THEME",
         u8"主题设计器",
         u8"编辑全部主题色、圆角和边框，实时预览并生成可直接粘贴的代码。",
         buildThemeDesigner},
    };
    return specs;
}

// ===== sidebar animator =====

namespace {

using namespace crui;

// 侧栏折叠动画只改变宽度和文字透明度，不删除子控件，避免折叠后布局跳动。
// Sidebar collapse animates width/text opacity without removing children, so
// vertical positions stay stable while the rail narrows.
class SidebarAnimator final : public Widget {
public:
    SidebarAnimator(Panel* sidebar,
                    StackLayout* layout,
                    std::vector<Navigation*> navigations,
                    std::vector<Label*> groupLabels,
                    Label* brand,
                    Label* subtitle,
                    Button* collapseButton,
                    Label* footer)
        : sidebar_(sidebar),
          layout_(layout),
          navigations_(std::move(navigations)),
          groupLabels_(std::move(groupLabels)),
          brand_(brand),
          subtitle_(subtitle),
          collapseButton_(collapseButton),
          footer_(footer) {
        setFocusable(false);
        setVisible(true);
    }

    // 折叠/展开：先切换视觉状态，再对宽度做一次缓动。
    // Toggle: switch visual state first, then ease the rail width.
    void toggle() {
        collapsed_ = !collapsed_;
        brand_->setColor(collapsed_ ? Color::transparent() : kText);
        subtitle_->setColor(collapsed_ ? Color::transparent() : kDim);
        for (Label* label : groupLabels_) {
            label->setColor(collapsed_ ? Color::transparent() : kDim);
        }
        footer_->setColor(collapsed_ ? Color::transparent() : kDim);
        for (Navigation* navigation : navigations_) {
            navigation->setCollapsed(collapsed_);
        }
        collapseButton_->setText(collapsed_ ? "»" : "«  折叠");

        const float from = sidebar_->preferredSize().width;
        const float to = collapsed_ ? 72.0f : 240.0f;
        animation_.start(from, to, 0.24f, Easing::EaseOutCubic);
        if (animation_.running()) {
            requestAnimation();
        } else {
            applyWidth(to);
        }
    }

    // 动画期间同步侧栏宽度与 StackLayout 边距。
    // Keep the rail width and StackLayout margin in sync during animation.
    bool onAnimationFrame(float deltaSeconds) override {
        if (!animation_.running()) {
            return false;
        }
        animation_.tick(deltaSeconds);
        applyWidth(animation_.value());
        if (!animation_.running()) {
            applyWidth(collapsed_ ? 72.0f : 240.0f);
            return false;
        }
        return true;
    }

private:
    // 窄栏时略微减小左右边距，给图标留出呼吸空间。
    // Slightly reduce horizontal insets in the narrow rail to give icons room.
    void applyWidth(float width) {
        const float t = std::clamp((240.0f - width) / 168.0f, 0.0f, 1.0f);
        const float inset = 18.0f - 10.0f * t;
        layout_->setMargin({inset, 22.0f, inset, 18.0f});
        sidebar_->setPreferredSize({width, 680.0f});
    }

    Panel* sidebar_ = nullptr;
    StackLayout* layout_ = nullptr;
    std::vector<Navigation*> navigations_;
    std::vector<Label*> groupLabels_;
    Label* brand_ = nullptr;
    Label* subtitle_ = nullptr;
    Button* collapseButton_ = nullptr;
    Label* footer_ = nullptr;
    Animation animation_;
    bool collapsed_ = false;
};

}  // namespace

// ===== GalleryApp implementation =====

// 构造顺序：Application → Window → TrayIcon → shell → pages。
// Construction order: Application -> Window -> TrayIcon -> shell -> pages.
GalleryApp::GalleryApp()
    : window_(1120, 780, "CruelUI Gallery"), tray_(window_) {
    window_.setBackground(kWindow);
    window_.setBackdropMaterial(BackdropMaterial::None);
    window_.setDarkTitleBar(true);

    // 托盘与窗口生命周期一致；菜单回调只捕获 this，不持有窗口副本。
    // Tray shares the app lifetime; callbacks capture this, never copy Window.
    tray_.setTooltip("CruelUI Gallery");
    tray_.setMenu({
        {"显示窗口", [this] { window_.show(); }},
        {"隐藏窗口", [this] { window_.hide(); }},
        {"", {}, true},
        {"退出", [this] { window_.close(); }},
    });
    tray_.show();

    buildShell();
    buildPages();
    selectPage(PageId::Overview);
}

int GalleryApp::run() {
    window_.show();
    return application_.exec();
}

void GalleryApp::selectPage(PageId id) {
    selectPage(static_cast<int>(id));
}

// 统一切换页面：隐藏其他页面并同步 Navigation 选中态。
// Central page switch: hide peers and keep Navigation selection in sync.
void GalleryApp::selectPage(int index) {
    if (index < 0 || index >= static_cast<int>(pages_.size())) {
        return;
    }
    for (int i = 0; i < static_cast<int>(pages_.size()); ++i) {
        pages_[static_cast<std::size_t>(i)]->setVisible(i == index);
    }
    for (const SidebarGroup& group : sidebarGroups_) {
        const int local = index - group.firstPage;
        group.navigation->setSelectedIndex(local >= 0 && local < group.count ? local : -1,
                                           false);
    }
}

// 构建固定外壳：根布局、侧栏、导航、页脚和内容容器。
// Build the fixed shell: root, sidebar, navigation, footer, and content host.
void GalleryApp::buildShell() {
    auto* root = window_.setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 16.0f, Insets{20.0f});

    // 侧栏 / Sidebar.
    auto* sidebar = window_.addChild<Panel>();
    sidebar->setBackground(kSidebar);
    sidebar->setPreferredSize({240.0f, 680.0f});
    root->add(*sidebar, 0.0f);

    auto* sideLayout = sidebar->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 5.0f, Insets{18.0f, 16.0f, 18.0f, 18.0f});
    auto* brand = addLabel(*sidebar, *sideLayout, "CRUELUI", 23.0f, 800, kText, 30.0f);
    auto* subtitle =
        addLabel(*sidebar, *sideLayout, "GALLERY / DIRECT2D", 8.5f, 700, kDim, 15.0f);

    auto* sidebarCollapse = sidebar->addChild<Button>("«  折叠");
    sidebarCollapse->setStyle(secondaryButtonStyle());
    sidebarCollapse->setPreferredSize({200.0f, 28.0f});
    sidebarCollapse->setTooltip("折叠/展开侧栏");
    sideLayout->add(*sidebarCollapse);

    auto* divider = sidebar->addChild<Panel>();
    divider->setBackground(Color::hex(0x1B2740));
    divider->setPreferredSize({200.0f, 1.0f});
    sideLayout->add(*divider);

    // 导航按页面注册表分组；每组一个 Navigation，页面下标保持全局连续。
    // Navigation is grouped by the page registry; one Navigation per group while
    // page indices stay globally contiguous.
    NavigationStyle navigationStyle;
    navigationStyle.background = Color::transparent();
    navigationStyle.indicator = kAccent;
    navigationStyle.itemHover = Color::hex(0x17233A);
    navigationStyle.text = Color::hex(0xC4D1E6);
    navigationStyle.selectedText = Color::white();
    navigationStyle.cornerRadius = 9.0f;
    navigationStyle.itemHeight = 30.0f;
    navigationStyle.spacing = 4.0f;
    navigationStyle.minWidth = 200.0f;
    navigationStyle.font.size = 11.0f;
    navigationStyle.font.weight = 600;
    navigationStyle.iconFont.family = "Segoe MDL2 Assets";
    navigationStyle.iconFont.size = 14.0f;
    navigationStyle.iconSize = 14.0f;
    navigationStyle.iconGap = 9.0f;
    navigationStyle.itemPadding = 12.0f;

    const PageGroup groups[] = {PageGroup::Start,
                                PageGroup::Controls,
                                PageGroup::Components,
                                PageGroup::Window};
    const char* groupTitles[] = {"开始", "基础控件", "布局与组件", "窗口"};
    std::vector<Navigation*> navigations;
    std::vector<Label*> groupLabels;
    sidebarGroups_.clear();
    for (std::size_t groupIndex = 0; groupIndex < std::size(groups); ++groupIndex) {
        const PageGroup group = groups[groupIndex];
        std::vector<NavigationItem> items;
        int firstPage = -1;
        int count = 0;
        for (std::size_t pageIndex = 0; pageIndex < pageSpecs().size(); ++pageIndex) {
            const PageSpec& spec = pageSpecs()[pageIndex];
            if (spec.group != group) {
                continue;
            }
            if (firstPage < 0) {
                firstPage = static_cast<int>(pageIndex);
            }
            items.push_back({spec.navLabel, spec.navIcon});
            ++count;
        }
        if (items.empty()) {
            continue;
        }

        auto* groupLabel =
            addLabel(*sidebar, *sideLayout, groupTitles[groupIndex], 8.5f, 700, kDim, 14.0f);
        groupLabels.push_back(groupLabel);

        auto* navigation = sidebar->addChild<Navigation>();
        navigation->setStyle(navigationStyle);
        navigation->setEntries(std::move(items));
        sideLayout->add(*navigation);
        const int first = firstPage;
        navigation->selectionChanged.connect([this, first](int local) {
            if (local >= 0) {
                selectPage(first + local);
            }
        });
        navigations.push_back(navigation);
        sidebarGroups_.push_back(SidebarGroup{group, navigation, firstPage, count});
    }

    // 底部弹性占位，把页脚推到底部。
    // Flexible spacer pushes the footer to the bottom.
    auto* spacer = sidebar->addChild<Widget>();
    spacer->setPreferredSize({1.0f, 1.0f});
    sideLayout->add(*spacer, 1.0f);
    // 页脚 / Footer.
    auto* footer =
        addLabel(*sidebar, *sideLayout, "v0.1.0 / C++17 / MSBuild", 9.0f, 500, kDim, 15.0f);

    auto* sidebarAnimator = window_.addChild<SidebarAnimator>(
        sidebar,
        sideLayout,
        std::move(navigations),
        std::move(groupLabels),
        brand,
        subtitle,
        sidebarCollapse,
        footer);
    sidebarAnimator->setBounds({0.0f, 0.0f, 0.0f, 0.0f});
    sidebarCollapse->clicked.connect([sidebarAnimator] { sidebarAnimator->toggle(); });

    // 页面内容宿主：具体页面由 buildPages() 创建。
    // Content host; concrete pages are created by buildPages().
    content_ = window_.addChild<Panel>();
    content_->setBackground(Color::transparent());
    root->add(*content_, 1.0f);
    pageLayout_ = content_->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 0.0f, Insets{});
}

// 按注册表顺序创建页面。标题区由 shell 统一注入，builder 只负责内容。
// Create pages in registry order. The shell injects the heading; builders only
// add page content.
void GalleryApp::buildPages() {
    pages_.reserve(pageSpecs().size());
    for (const PageSpec& spec : pageSpecs()) {
        auto* page = content_->addChild<Panel>();
        page->setBackground(Color::transparent());
        pageLayout_->add(*page, 1.0f);
        auto* layout = page->setLayout<StackLayout>(
            StackLayout::Direction::Vertical, 14.0f, Insets{});
        pages_.push_back(page);
        addPageHeader(*page, *layout, spec.eyebrow, spec.title, spec.subtitle);
        PageContext ctx{*this, window_, *page, *layout};
        spec.build(ctx);
    }
}

}  // namespace gallery

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    try {
        gallery::GalleryApp app;
        return app.run();
    } catch (const std::exception& error) {
        MessageBoxA(nullptr, error.what(), "CruelUI Gallery", MB_OK | MB_ICONERROR);
        return 1;
    }
}
