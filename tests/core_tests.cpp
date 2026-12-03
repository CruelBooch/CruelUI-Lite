#include <windows.h>

#include <cmath>
#include <iostream>

#include "crui/layout.h"
#include "crui/theme.h"
#include "crui/widgets.h"

namespace {

int g_failures = 0;

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "FAIL (line " << line << "): " << expression << '\n';
        ++g_failures;
    }
}

bool approx(float a, float b) {
    return std::fabs(a - b) < 0.001f;
}

#define CHECK(expression) check((expression), #expression, __LINE__)

void testLayout() {
    crui::Widget root;
    root.setBounds(0.0f, 0.0f, 400.0f, 300.0f);

    auto* layout = root.setLayout<crui::StackLayout>(crui::StackLayout::Direction::Vertical,
                                                     10.0f,
                                                     crui::Insets{20.0f});
    auto* first = root.addChild<crui::Widget>();
    first->setPreferredSize({100.0f, 40.0f});
    layout->add(*first);

    auto* second = root.addChild<crui::Widget>();
    second->setPreferredSize({100.0f, 60.0f});
    layout->add(*second);

    auto* flexible = root.addChild<crui::Widget>();
    flexible->setPreferredSize({100.0f, 10.0f});
    layout->add(*flexible, 1.0f);

    // StackLayout::add() triggers a reflow by itself.
    CHECK(approx(first->x(), 20.0f));
    CHECK(approx(first->y(), 20.0f));
    CHECK(approx(first->width(), 360.0f));
    CHECK(approx(first->height(), 40.0f));

    CHECK(approx(second->y(), 70.0f));
    CHECK(approx(second->height(), 60.0f));

    CHECK(approx(flexible->y(), 140.0f));
    CHECK(approx(flexible->height(), 140.0f));

    second->setVisible(false);
    CHECK(approx(flexible->y(), 70.0f));
    CHECK(approx(flexible->height(), 210.0f));

    root.removeChild(second);
    CHECK(approx(flexible->y(), 70.0f));

    // Layout property changes reflow through the host widget.
    layout->setSpacing(20.0f);
    CHECK(approx(flexible->y(), 80.0f));
    CHECK(approx(flexible->height(), 200.0f));
}

void testHorizontalLayout() {
    crui::Widget root;
    root.setBounds(0.0f, 0.0f, 300.0f, 200.0f);

    auto* layout = root.setLayout<crui::StackLayout>(crui::StackLayout::Direction::Horizontal,
                                                     12.0f,
                                                     crui::Insets{});
    auto* left = root.addChild<crui::Widget>();
    left->setPreferredSize({80.0f, 20.0f});
    layout->add(*left);

    auto* right = root.addChild<crui::Widget>();
    right->setPreferredSize({50.0f, 20.0f});
    layout->add(*right, 2.0f);

    CHECK(approx(left->width(), 80.0f));
    CHECK(approx(right->x(), 92.0f));
    CHECK(approx(right->width(), 208.0f));
    CHECK(approx(right->height(), 200.0f));
}

class InsetContentWidget final : public crui::Widget {
public:
    crui::Rect contentRect() const override {
        return {0.0f, 20.0f, width(), (std::max)(0.0f, height() - 20.0f)};
    }
};

void testContentRectLayout() {
    InsetContentWidget root;
    root.setBounds(0.0f, 0.0f, 300.0f, 200.0f);
    auto* layout = root.setLayout<crui::StackLayout>(crui::StackLayout::Direction::Vertical,
                                                     0.0f,
                                                     crui::Insets{});
    auto* child = root.addChild<crui::Widget>();
    child->setPreferredSize({50.0f, 30.0f});
    layout->add(*child);

    CHECK(approx(child->y(), 20.0f));
    CHECK(approx(child->height(), 30.0f));
    CHECK(approx(child->width(), 300.0f));
}

void testTreeCoordinates() {
    crui::Widget parent;
    parent.setBounds(10.0f, 20.0f, 300.0f, 200.0f);
    auto* child = parent.addChild<crui::Widget>();
    child->setBounds(5.0f, 6.0f, 10.0f, 10.0f);

    const crui::Point windowPoint = child->mapToWindow({1.0f, 1.0f});
    CHECK(approx(windowPoint.x, 16.0f));
    CHECK(approx(windowPoint.y, 27.0f));

    const crui::Point local = child->mapFromWindow({16.0f, 27.0f});
    CHECK(approx(local.x, 1.0f));
    CHECK(approx(local.y, 1.0f));
    CHECK(child->parent() == &parent);

    auto* panel = parent.addChild<crui::Widget>();
    panel->setBounds(20.0f, 30.0f, 100.0f, 80.0f);
    auto* leaf = panel->addChild<crui::Widget>();
    leaf->setBounds(10.0f, 15.0f, 20.0f, 20.0f);

    CHECK(parent.hitTest({35.0f, 50.0f}) == leaf);
    CHECK(parent.hitTest({25.0f, 35.0f}) == panel);
    CHECK(parent.hitTest({500.0f, 500.0f}) == nullptr);
}

void testButton() {
    crui::Button button("Click");
    button.setBounds(0.0f, 0.0f, 120.0f, 38.0f);

    int clicks = 0;
    button.clicked.connect([&clicks] { ++clicks; });

    crui::MouseEvent down;
    down.position = {10.0f, 10.0f};
    down.button = crui::MouseButton::Left;
    CHECK(button.onMouseDown(down));

    crui::MouseEvent up = down;
    CHECK(button.onMouseUp(up));
    CHECK(clicks == 1);

    // Releasing outside cancels the click.
    CHECK(button.onMouseDown(down));
    crui::MouseEvent outside = down;
    outside.position = {200.0f, 200.0f};
    CHECK(button.onMouseUp(outside));
    CHECK(clicks == 1);

    crui::KeyEvent key;
    key.key = crui::Key::Space;
    CHECK(button.onKeyDown(key));
    CHECK(clicks == 2);
}

void testCheckBox() {
    crui::CheckBox box("Enable", false);
    box.setBounds(0.0f, 0.0f, 160.0f, 28.0f);

    int toggles = 0;
    bool lastValue = false;
    box.toggled.connect([&](bool value) {
        ++toggles;
        lastValue = value;
    });

    crui::MouseEvent down;
    down.button = crui::MouseButton::Left;
    down.position = {5.0f, 10.0f};
    CHECK(box.onMouseDown(down));
    CHECK(box.onMouseUp(down));
    CHECK(box.checked());
    CHECK(toggles == 1);
    CHECK(lastValue);

    crui::KeyEvent key;
    key.key = crui::Key::Space;
    CHECK(box.onKeyDown(key));
    CHECK(!box.checked());
    CHECK(toggles == 2);
}

void testSlider() {
    crui::Slider slider(0.0f);
    slider.setBounds(0.0f, 0.0f, 100.0f, 30.0f);

    int changes = 0;
    float lastValue = -1.0f;
    slider.valueChanged.connect([&](float value) {
        ++changes;
        lastValue = value;
    });

    crui::KeyEvent key;
    key.key = crui::Key::Right;
    CHECK(slider.onKeyDown(key));
    CHECK(approx(slider.value(), 0.05f));
    CHECK(changes == 1);
    CHECK(approx(lastValue, 0.05f));

    crui::MouseEvent down;
    down.button = crui::MouseButton::Left;
    down.position = {9.0f, 15.0f};
    CHECK(slider.onMouseDown(down));
    CHECK(approx(slider.value(), 0.0f));

    crui::MouseEvent move;
    move.button = crui::MouseButton::Left;
    move.position = {50.0f, 15.0f};
    CHECK(slider.onMouseMove(move));
    CHECK(approx(slider.value(), 0.5f));

    CHECK(slider.onMouseUp(move));
    CHECK(!slider.onMouseMove(move));
}

void testTextBox() {
    crui::TextBox box("abc");
    box.setBounds(0.0f, 0.0f, 220.0f, 34.0f);

    int changes = 0;
    box.textChanged.connect([&changes](const std::string&) { ++changes; });

    CHECK(box.onTextInput(U'd'));
    CHECK(box.text() == "abcd");
    CHECK(changes == 1);

    crui::KeyEvent backspace;
    backspace.key = crui::Key::Backspace;
    CHECK(box.onKeyDown(backspace));
    CHECK(box.text() == "abc");

    box.selectAll();
    CHECK(box.hasSelection());
    CHECK(box.onTextInput(U'x'));
    CHECK(box.text() == "x");
    CHECK(box.caretIndex() == 1);
    CHECK(!box.hasSelection());

    bool submitted = false;
    box.submitted.connect([&submitted] { submitted = true; });
    crui::KeyEvent enter;
    enter.key = crui::Key::Enter;
    CHECK(box.onKeyDown(enter));
    CHECK(submitted);
    CHECK(box.text() == "x");

    submitted = false;
    box.setText("focus submit", false);
    box.onFocusOut();
    CHECK(!submitted);

    box.onPointerPressOutside();
    CHECK(submitted);
    submitted = false;
    box.onPointerPressOutside();
    CHECK(!submitted);

    box.setText("hello");
    box.setCaretIndex(1);
    crui::KeyEvent shiftRight;
    shiftRight.key = crui::Key::Right;
    shiftRight.shift = true;
    CHECK(box.onKeyDown(shiftRight));
    CHECK(box.selectionBegin() == 1);
    CHECK(box.selectionEnd() == 2);
    CHECK(box.onTextInput(U'X'));
    CHECK(box.text() == "hXllo");

    box.setText("你好");
    CHECK(box.caretIndex() == 2);
    CHECK(box.onTextInput(U'！'));
    CHECK(box.text() == "你好！");
}

void testTextEdit() {
    crui::TextEdit edit("a");
    edit.setBounds(0.0f, 0.0f, 300.0f, 120.0f);

    crui::KeyEvent enter;
    enter.key = crui::Key::Enter;
    CHECK(edit.onKeyDown(enter));
    CHECK(edit.text() == "a\n");

    CHECK(edit.onTextInput(U'b'));
    CHECK(edit.text() == "a\nb");

    edit.setCaretIndex(0);
    crui::KeyEvent down;
    down.key = crui::Key::Down;
    CHECK(edit.onKeyDown(down));
    CHECK(edit.caretIndex() == 2);
}

void testReadOnlyTextInput() {
    crui::TextBox box("fixed");
    box.setReadOnly(true);
    CHECK(!box.onTextInput(U'x'));
    CHECK(box.text() == "fixed");

    crui::KeyEvent backspace;
    backspace.key = crui::Key::Backspace;
    CHECK(box.onKeyDown(backspace));
    CHECK(box.text() == "fixed");
}

void testAnimation() {
    crui::Animation animation;
    animation.start(0.0f, 1.0f, 1.0f, crui::Easing::Linear);
    CHECK(animation.running());
    animation.tick(0.25f);
    CHECK(approx(animation.value(), 0.25f));
    animation.tick(0.5f);
    CHECK(approx(animation.value(), 0.75f));
    animation.tick(0.5f);
    CHECK(approx(animation.value(), 1.0f));
    CHECK(!animation.running());

    animation.snapTo(0.3f);
    CHECK(approx(animation.value(), 0.3f));
    CHECK(!animation.running());

    animation.start(0.0f, 1.0f, 0.0f);
    CHECK(!animation.running());
    CHECK(approx(animation.value(), 1.0f));

    crui::setAnimationsEnabled(false);
    animation.start(0.0f, 1.0f, 1.0f);
    CHECK(!animation.running());
    CHECK(approx(animation.value(), 1.0f));

    crui::setAnimationsEnabled(true);
    animation.start(0.0f, 1.0f, 1.0f);
    CHECK(animation.running());
    crui::setAnimationsEnabled(false);
    animation.tick(0.25f);
    CHECK(!animation.running());
    CHECK(approx(animation.value(), 1.0f));
    crui::setAnimationsEnabled(true);

    animation.start(0.0f, 1.0f, 1.0f, crui::Easing::EaseInOutQuart);
    animation.tick(0.5f);
    CHECK(approx(animation.value(), 0.5f));
    animation.tick(0.25f);
    CHECK(approx(animation.value(), 0.96875f));
    animation.tick(0.25f);
    CHECK(approx(animation.value(), 1.0f));
}

void testExtraControls() {
    crui::SpinBox spinner(3, 0, 5, 2);
    crui::KeyEvent up;
    up.key = crui::Key::Up;
    CHECK(spinner.onKeyDown(up));
    CHECK(spinner.value() == 5);

    crui::KeyEvent down;
    down.key = crui::Key::Down;
    CHECK(spinner.onKeyDown(down));
    CHECK(spinner.value() == 3);

    crui::PasswordBox password;
    password.setText("secret", false);
    CHECK(password.passwordMode());
    CHECK(password.text() == "secret");

    crui::Separator separator;
    separator.setThickness(2.0f);
    CHECK(separator.orientation() == crui::Separator::Orientation::Horizontal);

    crui::ColorPicker color;
    color.setColor(crui::Color::hex(0x112233), false);
    CHECK(approx(color.color().r * 255.0f, 17.0f));

    crui::DatePicker date;
    date.setDate({2024, 2, 31}, false);
    CHECK(date.date() == (crui::CalendarDate{2024, 2, 29}));

    crui::Image image("assets/crui_preview.png");
    CHECK(image.path() == "assets/crui_preview.png");
    CHECK(image.fit() == crui::ImageFit::Contain);
    image.setFit(crui::ImageFit::Cover);
    CHECK(image.fit() == crui::ImageFit::Cover);

    crui::ColorPicker picker;
    picker.setRgb({255, 0, 0, 1.0f}, false);
    CHECK(picker.rgb().r == 255);
    CHECK(picker.rgb().g == 0);
    picker.setHsv({120.0f, 1.0f, 1.0f, 1.0f}, false);
    CHECK(picker.hex() == "#00FF00");
    picker.setHsl({240.0f, 1.0f, 0.5f, 1.0f}, false);
    CHECK(picker.hex() == "#0000FF");
    CHECK(picker.setHex("#0F0", false));
    CHECK(picker.hex() == "#00FF00");
    picker.setAlpha(0.5f, false);
    CHECK(approx(picker.color().a, 0.5f));

    crui::Navigation navigation;
    navigation.setItems({"一", "二", "三"});
    CHECK(navigation.selectedIndex() == 0);
    navigation.setSelectedIndex(2, false);
    CHECK(navigation.selectedIndex() == 2);
    navigation.setOrientation(crui::NavigationOrientation::Horizontal);
    CHECK(navigation.orientation() == crui::NavigationOrientation::Horizontal);

    crui::Navigation iconNavigation;
    iconNavigation.setEntries({{"Home", "\uE80F"}, {"Edit", "\uE70F"}});
    CHECK(iconNavigation.items().size() == 2);
    CHECK(iconNavigation.items()[0].icon == "\uE80F");
    iconNavigation.setCollapsed(true);
    CHECK(iconNavigation.collapsed());
}

namespace {
class CountingLayout final : public crui::Layout {
public:
    void apply(crui::Widget&, const crui::Rect&) override {}
    crui::Size measure(const crui::Widget&) const override {
        ++measures;
        return {123.0f, 45.0f};
    }
    mutable int measures = 0;
};
}  // namespace

void testTextUndoRedo() {
    crui::TextBox box;
    box.setText("abc", false);
    box.setCaretIndex(3);
    CHECK(!box.canUndo());

    box.onTextInput(U'd');
    CHECK(box.text() == "abcd");
    CHECK(box.canUndo());
    CHECK(box.undo());
    CHECK(box.text() == "abc");
    CHECK(box.canRedo());
    CHECK(box.redo());
    CHECK(box.text() == "abcd");

    box.setText("x", false);
    box.setCaretIndex(1);
    box.onTextInput(U'y');
    box.onTextInput(U'z');
    CHECK(box.text() == "xyz");
    CHECK(box.undo());
    CHECK(box.text() == "x");
    CHECK(!box.canUndo());

    box.setText("programmatic", false);
    CHECK(!box.canUndo());
    CHECK(!box.canRedo());
}

void testSizeHintCache() {
    crui::Panel panel;
    auto layout = std::make_unique<CountingLayout>();
    CountingLayout* counter = layout.get();
    panel.setLayout(std::move(layout));
    panel.setAutoSize(true, true);
    panel.sizeHint();
    panel.sizeHint();
    CHECK(counter->measures == 1);
    panel.setPreferredSize({200.0f, 50.0f});
    panel.sizeHint();
    CHECK(counter->measures == 2);
}

void testThemeCustomState() {
    const crui::ThemeColors originalColors = crui::Theme::colors();
    const crui::ThemeShape originalShape = crui::Theme::shape();

    crui::ThemeColors colors = originalColors;
    colors.accent = crui::Color::hex(0x123456);
    crui::Theme::setColors(colors);
    CHECK(crui::Theme::hasCustomColors());
    CHECK(crui::Theme::accent() == colors.accent);
    CHECK(crui::Theme::colors().accent == colors.accent);
    CHECK(crui::Theme::mapColor(crui::Color::hex(0x101A2C)) == colors.surface);

    crui::ThemeShape shape = originalShape;
    shape.cardRadius = 18.0f;
    shape.controlRadius = 12.0f;
    shape.smallRadius = 8.0f;
    shape.borderWidth = 2.0f;
    crui::Theme::setShape(shape);
    CHECK(crui::Theme::hasCustomShape());
    CHECK(approx(crui::Theme::shape().cardRadius, 18.0f));
    CHECK(approx(crui::Theme::cardRadius(8.0f), 18.0f));
    CHECK(approx(crui::Theme::controlRadius(9.0f, 120.0f, 36.0f), 12.0f));
    CHECK(approx(crui::Theme::borderWidth(1.0f), 2.0f));
    CHECK(approx(crui::Theme::smallRadius(4.0f), 8.0f));

    crui::Theme::setColors(originalColors);
    crui::Theme::setShape(originalShape);
}

void testFlowAndAlignment() {
    crui::Panel flowHost;
    flowHost.setBounds(crui::Rect{0.0f, 0.0f, 120.0f, 100.0f});
    auto* flow = flowHost.setLayout<crui::FlowLayout>(5.0f, crui::Insets{});
    auto* a = flowHost.addChild<crui::Label>("A", 12.0f, 400);
    a->setPreferredSize({50.0f, 20.0f});
    flow->add(*a);
    auto* b = flowHost.addChild<crui::Label>("B", 12.0f, 400);
    b->setPreferredSize({50.0f, 20.0f});
    flow->add(*b);
    auto* c = flowHost.addChild<crui::Label>("C", 12.0f, 400);
    c->setPreferredSize({50.0f, 20.0f});
    flow->add(*c);

    CHECK(approx(a->y(), 0.0f));
    CHECK(approx(b->y(), 0.0f));
    CHECK(approx(c->y(), 25.0f));
    CHECK(approx(c->x(), 0.0f));

    crui::Panel alignHost;
    alignHost.setBounds(crui::Rect{0.0f, 0.0f, 200.0f, 80.0f});
    auto* align = alignHost.setLayout<crui::StackLayout>(
        crui::StackLayout::Direction::Vertical, 0.0f, crui::Insets{});
    align->setCrossAlign(crui::StackLayout::CrossAlign::Center);
    auto* item = alignHost.addChild<crui::Panel>();
    item->setPreferredSize({100.0f, 20.0f});
    align->add(*item);
    CHECK(approx(item->x(), 50.0f));
    CHECK(approx(item->width(), 100.0f));

    crui::Label label("auto label", 14.0f, 400);
    label.setPreferredSize({80.0f, 0.0f});
    label.setAutoSize(true, true);
    CHECK(label.sizeHint().width > 0.0f);
    CHECK(label.sizeHint().height > 0.0f);

    crui::Panel gridHost;
    gridHost.setBounds(crui::Rect{0.0f, 0.0f, 200.0f, 80.0f});
    auto* grid = gridHost.setLayout<crui::GridLayout>(2, 0.0f, crui::Insets{});
    grid->setColumnStretch({1.0f, 3.0f});
    auto* left = gridHost.addChild<crui::Panel>();
    left->setPreferredSize({50.0f, 20.0f});
    grid->add(*left, 0, 0);
    auto* right = gridHost.addChild<crui::Panel>();
    right->setPreferredSize({50.0f, 20.0f});
    grid->add(*right, 0, 1);
    CHECK(approx(left->width(), 50.0f));
    CHECK(approx(right->width(), 150.0f));

    crui::Panel suspendHost;
    suspendHost.setBounds(crui::Rect{0.0f, 0.0f, 200.0f, 100.0f});
    auto* suspendLayout = suspendHost.setLayout<crui::StackLayout>(
        crui::StackLayout::Direction::Vertical, 0.0f, crui::Insets{});
    suspendHost.setLayoutSuspended(true);
    auto* suspended = suspendHost.addChild<crui::Panel>();
    suspended->setPreferredSize({40.0f, 24.0f});
    suspendLayout->add(*suspended);
    CHECK(suspended->height() <= 0.0f); // untouched before resume
    suspendHost.resumeLayout();
    CHECK(approx(suspended->height(), 24.0f));
}

void testAutoLayout() {
    crui::Panel card;
    auto* layout = card.setLayout<crui::StackLayout>(
        crui::StackLayout::Direction::Vertical,
        5.0f,
        crui::Insets{10.0f});
    auto* first = card.addChild<crui::Label>("A", 12.0f, 400);
    first->setPreferredSize({100.0f, 20.0f});
    layout->add(*first);
    auto* second = card.addChild<crui::Label>("B", 12.0f, 400);
    second->setPreferredSize({120.0f, 30.0f});
    layout->add(*second);

    card.setAutoSize(true, true);
    const crui::Size hint = card.sizeHint();
    CHECK(approx(hint.width, 140.0f));   // max child width + horizontal margin
    CHECK(approx(hint.height, 75.0f));   // 20 + 5 + 30 + vertical margin

    card.setMaxSize({130.0f, 70.0f});
    CHECK(approx(card.sizeHint().width, 130.0f));
    CHECK(approx(card.sizeHint().height, 70.0f));

    card.setMaxSize({1000.0f, 1000.0f});
    card.setMinSize({0.0f, 90.0f});
    CHECK(approx(card.sizeHint().height, 90.0f));
}

void testTextEditHorizontalScrollbarInput() {
    crui::TextEdit edit;
    edit.setBounds(crui::Rect{0.0f, 0.0f, 220.0f, 80.0f});
    edit.setWordWrap(false);
    edit.setText("this is a deliberately very long line that must overflow horizontally\n"
                 "line\nline\nline\nline\nline\nline\nline");
    edit.setCaretIndex(0);

    crui::MouseEvent down;
    down.button = crui::MouseButton::Left;
    down.position = {100.0f, 70.0f};
    edit.onMouseDown(down);
    const float first = edit.scrollX();
    CHECK(first > 0.0f);

    crui::MouseEvent move;
    move.button = crui::MouseButton::Left;
    move.position = {180.0f, 70.0f};
    edit.onMouseMove(move);
    CHECK(edit.scrollX() > first);
}

void testTextEditRightClickSelection() {
    crui::TextEdit edit;
    edit.setBounds(crui::Rect{0.0f, 0.0f, 300.0f, 80.0f});
    edit.setText("abcdefghij");
    edit.setCaretIndex(2);
    edit.setCaretIndex(7, true);
    CHECK(edit.hasSelection());

    crui::MouseEvent inside;
    inside.button = crui::MouseButton::Right;
    inside.position = {10.0f + 8.4f * 4.0f, 20.0f};
    edit.onMouseDown(inside);
    CHECK(edit.hasSelection());

    crui::MouseEvent outside;
    outside.button = crui::MouseButton::Right;
    outside.position = {10.0f + 8.4f * 9.0f, 20.0f};
    edit.onMouseDown(outside);
    CHECK(!edit.hasSelection());
}

void testTextEditScrollbarCursor() {
    crui::TextEdit edit;
    edit.setBounds(crui::Rect{0.0f, 0.0f, 200.0f, 80.0f});
    edit.setWordWrap(false);
    edit.setText("line\nline\nline\nline\nline\nline\nline\nline");
    edit.setCaretIndex(0);
    CHECK(edit.cursorForPosition({187.0f, 20.0f}) == crui::Cursor::Arrow);
    CHECK(edit.cursorForPosition({50.0f, 20.0f}) == crui::Cursor::IBeam);
}

void testChatComposer() {
    crui::ChatComposer composer;
    CHECK(composer.editor() != nullptr);
    CHECK(composer.permission() != nullptr);
    CHECK(composer.model() != nullptr);

    std::string sent;
    composer.submitted.connect([&sent](const std::string& value) { sent = value; });

    composer.editor()->setText("hello");
    composer.sendButton()->clicked.emit();
    CHECK(sent == "hello");
    CHECK(composer.text().empty());

    composer.editor()->setText("enter");
    crui::KeyEvent enter;
    enter.key = crui::Key::Enter;
    CHECK(composer.editor()->onKeyDown(enter));
    CHECK(sent == "enter");
    CHECK(composer.text().empty());
}

void testGridAndScroll() {
    crui::Panel gridHost;
    gridHost.setBounds(0.0f, 0.0f, 400.0f, 300.0f);
    auto* grid = gridHost.setLayout<crui::GridLayout>(
        2, 10.0f, crui::Insets{10.0f});

    auto* label = gridHost.addChild<crui::Label>("Name", 12.0f, 400);
    label->setPreferredSize({100.0f, 30.0f});
    auto* input = gridHost.addChild<crui::TextBox>();
    input->setPreferredSize({200.0f, 40.0f});
    grid->add(*label, 0, 0);
    grid->add(*input, 0, 1);
    gridHost.relayout();

    CHECK(approx(label->x(), 10.0f));
    CHECK(approx(label->width(), 185.0f));
    CHECK(approx(input->x(), 205.0f));
    CHECK(approx(input->width(), 185.0f));
    CHECK(approx(label->y(), input->y()));

    crui::ScrollView scroll;
    scroll.setBounds(0.0f, 0.0f, 300.0f, 200.0f);
    auto* content = scroll.setContent<crui::Panel>();
    content->setPreferredSize({280.0f, 500.0f});
    scroll.refresh();
    CHECK(scroll.scrollbarVisible());
    scroll.setScrollY(100.0f);
    CHECK(approx(scroll.scrollY(), 100.0f));

    crui::WheelEvent wheel;
    wheel.delta = -1.0f;
    CHECK(scroll.onWheel(wheel));
    scroll.onAnimationFrame(0.2f);
    CHECK(scroll.scrollY() > 100.0f);
    scroll.setScrollY(1000.0f);
    CHECK(approx(scroll.scrollY(), 300.0f));
}

void testTheme() {
    CHECK(crui::Theme::mode() == crui::ThemeMode::Dark);
    const crui::ThemeColors dark = crui::Theme::colors();

    crui::Theme::setMode(crui::ThemeMode::Light);
    CHECK(!crui::Theme::isDark());
    CHECK(crui::Theme::colors().window == crui::Color::hex(0xF2F5FA));
    CHECK(crui::Theme::mapColor(crui::Color::hex(0x080D18)) ==
          crui::Theme::colors().window);

    crui::Theme::setAccent(crui::Color::hex(0xA855F7));
    CHECK(crui::Theme::colors().accent == crui::Color::hex(0xA855F7));

    crui::Theme::setMode(crui::ThemeMode::Dark);
    crui::Theme::setAccent(crui::Color::hex(0x5B8CFF));
    CHECK(crui::Theme::colors().window == dark.window);
}

void testWidgetFocusAndLayers() {
    crui::Widget root;
    root.setBounds(0.0f, 0.0f, 300.0f, 200.0f);

    auto* first = root.addChild<crui::Widget>();
    auto* second = root.addChild<crui::Widget>();
    first->setBounds(0.0f, 0.0f, 100.0f, 100.0f);
    second->setBounds(20.0f, 20.0f, 100.0f, 100.0f);

    CHECK(first->focusable());
    first->setFocusable(false);
    CHECK(!first->focusable());
    CHECK(first->showFocusRing());
    first->setShowFocusRing(false);
    CHECK(!first->showFocusRing());

    CHECK(crui::focusRingsEnabled());
    crui::setFocusRingsEnabled(false);
    CHECK(!second->showFocusRing());
    crui::setFocusRingsEnabled(true);
    CHECK(second->showFocusRing());

    CHECK(first->clipToBounds());
    first->setClipToBounds(false);
    CHECK(!first->clipToBounds());

    CHECK(root.children()[0].get() == first);
    CHECK(root.children()[1].get() == second);
    first->raise();
    CHECK(root.children()[1].get() == first);
    first->lower();
    CHECK(root.children()[0].get() == first);

    auto* overlay = root.addChild<crui::Widget>();
    overlay->setBounds(0.0f, 0.0f, 300.0f, 200.0f);
    overlay->setHitTestEnabled(false);
    CHECK(root.hitTest({10.0f, 10.0f}) == first);
    overlay->setHitTestEnabled(true);
    CHECK(root.hitTest({10.0f, 10.0f}) == overlay);
}

void testRadioButton() {
    crui::Panel group;
    group.setBounds(0.0f, 0.0f, 300.0f, 120.0f);

    auto* compact = group.addChild<crui::RadioButton>("Compact", 1, true);
    auto* comfortable = group.addChild<crui::RadioButton>("Comfortable", 1, false);
    auto* other = group.addChild<crui::RadioButton>("Other", 2, false);
    compact->setBounds(0.0f, 0.0f, 180.0f, 28.0f);
    comfortable->setBounds(0.0f, 30.0f, 180.0f, 28.0f);
    other->setBounds(0.0f, 60.0f, 180.0f, 28.0f);

    CHECK(compact->checked());
    comfortable->setChecked(true);
    CHECK(!compact->checked());
    CHECK(comfortable->checked());

    other->setChecked(true);
    CHECK(comfortable->checked());
    CHECK(other->checked());

    other->setGroup(1);
    other->setChecked(true);
    CHECK(!comfortable->checked());
    CHECK(other->checked());

    crui::KeyEvent space;
    space.key = crui::Key::Space;
    CHECK(compact->onKeyDown(space));
    CHECK(compact->checked());
    CHECK(!other->checked());
}

void testToggleSwitch() {
    crui::ToggleSwitch toggle("Notifications", false);
    toggle.setBounds(0.0f, 0.0f, 200.0f, 28.0f);

    crui::KeyEvent space;
    space.key = crui::Key::Space;
    CHECK(toggle.onKeyDown(space));
    CHECK(toggle.checked());

    CHECK(toggle.onKeyDown(space));
    CHECK(!toggle.checked());

    toggle.setChecked(true);
    CHECK(toggle.checked());
}

void testProgressBar() {
    crui::ProgressBar progress(0.25f);
    progress.setBounds(0.0f, 0.0f, 200.0f, 10.0f);
    CHECK(approx(progress.value(), 0.25f));

    int changes = 0;
    progress.valueChanged.connect([&changes](float) { ++changes; });
    progress.setValue(0.75f);
    CHECK(approx(progress.value(), 0.75f));
    CHECK(changes == 1);

    progress.setValue(1.5f);
    CHECK(approx(progress.value(), 1.0f));
    progress.setValue(-1.0f);
    CHECK(approx(progress.value(), 0.0f));
}

void testTextInputNormalization() {
    crui::TextBox singleLine("a\nb\tc");
    CHECK(singleLine.text() == "a b c");

    crui::TextEdit multiLine("a\r\nb");
    CHECK(multiLine.text() == "a\nb");

    crui::TextBox selectable("abcdef");
    selectable.select(2, 5);
    CHECK(selectable.selectionBegin() == 2);
    CHECK(selectable.selectionEnd() == 5);
    CHECK(selectable.onTextInput(U'X'));
    CHECK(selectable.text() == "abXf");
}

void testSignalDisconnect() {
    crui::Signal<int> signal;
    int total = 0;
    const int first = signal.connect([&](int value) { total += value; });
    signal.connect([&](int value) { total += value * 10; });

    signal.emit(2);
    CHECK(total == 22);

    signal.disconnect(first);
    signal.emit(3);
    CHECK(total == 52);
}

}  // namespace

int main() {
    testTheme();
    testLayout();
    testHorizontalLayout();
    testContentRectLayout();
    testTreeCoordinates();
    testButton();
    testCheckBox();
    testSlider();
    testTextBox();
    testTextEdit();
    testReadOnlyTextInput();
    testTextInputNormalization();
    testAnimation();
    testExtraControls();
    testTextEditHorizontalScrollbarInput();
    testTextUndoRedo();
    testSizeHintCache();
    testThemeCustomState();
    testFlowAndAlignment();
    testAutoLayout();
    testTextEditRightClickSelection();
    testTextEditScrollbarCursor();
    testChatComposer();
    testGridAndScroll();
    testWidgetFocusAndLayers();
    testRadioButton();
    testToggleSwitch();
    testProgressBar();
    testSignalDisconnect();

    if (g_failures != 0) {
        std::cerr << g_failures << " test failure(s)\n";
        return 1;
    }

    std::cout << "All CruelUI core tests passed.\n";
    return 0;
}
