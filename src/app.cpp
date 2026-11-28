#include "crui/app.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "crui/widgets.h"

namespace crui {
namespace {

const Color kBackground = Color::hex(0x0E1526);
const Color kTitle = Color::hex(0xEAF1FF);
const Color kMuted = Color::hex(0x8A9AB7);

TextInputStyle inputStyle() {
    TextInputStyle style;
    style.font.family = "Microsoft YaHei UI";
    style.background = Color::hex(0x0A111E);
    style.border = Color::hex(0x1B2740);
    style.focusBorder = Color::hex(0x5B8CFF);
    style.text = kTitle;
    style.placeholder = Color::hex(0x5D6D89);
    style.selection = Color::hex(0x5B8CFF, 0.30f);
    style.caret = Color::hex(0x5B8CFF);
    style.font.size = 14.0f;
    style.padding = Insets{12.0f, 7.0f, 12.0f, 7.0f};
    style.cornerRadius = 9.0f;
    return style;
}

CheckBoxStyle checkBoxStyle() {
    CheckBoxStyle style;
    style.boxBackground = Color::hex(0x0A111E);
    style.boxBorder = Color::hex(0x34465F);
    style.checkedBackground = Color::hex(0x5B8CFF);
    style.checkColor = Color::hex(0x08101F);
    style.textColor = Color::hex(0xCDDAEE);
    style.font.size = 12.0f;
    return style;
}

ToggleSwitchStyle toggleStyle() {
    ToggleSwitchStyle style;
    style.trackOff = Color::hex(0x1C2941);
    style.trackOn = Color::hex(0x5B8CFF);
    style.thumb = Color::hex(0xEAF1FF);
    style.textColor = Color::hex(0xCDDAEE);
    style.font.size = 12.0f;
    return style;
}

SliderStyle sliderStyle() {
    SliderStyle style;
    style.track = Color::hex(0x1C2941);
    style.fill = Color::hex(0x5B8CFF);
    style.thumb = Color::hex(0xEAF1FF);
    style.thumbBorder = Color::hex(0x5B8CFF);
    style.trackHeight = 6.0f;
    style.thumbRadius = 9.0f;
    return style;
}

ProgressBarStyle progressStyle() {
    ProgressBarStyle style;
    style.track = Color::hex(0x1C2941);
    style.fill = Color::hex(0x5B8CFF);
    style.trackHeight = 7.0f;
    return style;
}

RadioButtonStyle radioStyle() {
    RadioButtonStyle style;
    style.circleBackground = Color::hex(0x0A111E);
    style.circleBorder = Color::hex(0x34465F);
    style.checkedBackground = Color::hex(0x5B8CFF);
    style.dot = Color::hex(0xB9D0FF);
    style.textColor = Color::hex(0xCDDAEE);
    style.font.size = 12.0f;
    return style;
}

}  // namespace

App::App(int width, int height, std::string title) {
    ownedApplication_ = std::make_unique<Application>();
    ownedWindow_ = std::make_unique<Window>(
        std::max(1, width), std::max(1, height), std::move(title));
    application_ = ownedApplication_.get();
    window_ = ownedWindow_.get();
    initialize(static_cast<float>(std::max(1, width)),
               static_cast<float>(std::max(1, height)));
}

App::App(Window& window) {
    application_ = Application::instance();
    if (application_ == nullptr) {
        throw std::logic_error(
            "crui::App(Window&) requires an Application created before the Window");
    }
    window_ = &window;
    initialize(static_cast<float>(std::max(1, static_cast<int>(window.width()))),
               static_cast<float>(std::max(1, static_cast<int>(window.height()))));
}

void App::initialize(float minimumWidth, float minimumHeight) {
    window_->setBackground(kBackground);
    window_->setDarkTitleBar(true);
    window_->setTitleBarHeight(48.0f);
    window_->setMinimumSize({minimumWidth, minimumHeight});
    layout_ = window_->setLayout<StackLayout>(StackLayout::Direction::Vertical,
                                              14.0f,
                                              Insets{28.0f});
}

Label& App::title(std::string text) {
    Label& widget = add<Label>(std::move(text), 26.0f, 700);
    widget.setColor(kTitle);
    widget.setWrap(true);
    widget.setPreferredSize({420.0f, 40.0f});
    return widget;
}

Label& App::text(std::string text) {
    Label& widget = add<Label>(std::move(text), 13.0f, 400);
    widget.setColor(kMuted);
    widget.setWrap(true);
    widget.setPreferredSize({420.0f, 22.0f});
    return widget;
}

Label& App::label(std::string text, float fontSize, int weight) {
    Label& widget = add<Label>(std::move(text), fontSize, weight);
    widget.setColor(kTitle);
    widget.setPreferredSize({420.0f, std::max(18.0f, fontSize * 1.6f)});
    return widget;
}

Button& App::button(std::string text, std::function<void()> onClick) {
    Button& widget = add<Button>(std::move(text));
    widget.setPreferredSize({160.0f, 40.0f});
    if (onClick) {
        widget.clicked.connect(std::move(onClick));
    }
    return widget;
}

TextBox& App::input(std::string placeholder) {
    TextBox& widget = add<TextBox>();
    widget.setPlaceholder(std::move(placeholder));
    widget.setStyle(inputStyle());
    widget.setPreferredSize({420.0f, 40.0f});
    return widget;
}

TextEdit& App::textArea(std::string text) {
    TextEdit& widget = add<TextEdit>(std::move(text));
    widget.setStyle(inputStyle());
    widget.setPreferredSize({420.0f, 140.0f});
    return widget;
}

CheckBox& App::checkBox(std::string text, bool checked) {
    CheckBox& widget = add<CheckBox>(std::move(text), checked);
    widget.setStyle(checkBoxStyle());
    widget.setPreferredSize({420.0f, 28.0f});
    return widget;
}

ToggleSwitch& App::toggle(std::string text, bool checked) {
    ToggleSwitch& widget = add<ToggleSwitch>(std::move(text), checked);
    widget.setStyle(toggleStyle());
    widget.setPreferredSize({420.0f, 28.0f});
    return widget;
}

Slider& App::slider(float value) {
    Slider& widget = add<Slider>(value);
    widget.setStyle(sliderStyle());
    widget.setPreferredSize({420.0f, 32.0f});
    return widget;
}

ProgressBar& App::progress(float value) {
    ProgressBar& widget = add<ProgressBar>(value);
    widget.setStyle(progressStyle());
    widget.setPreferredSize({420.0f, 16.0f});
    return widget;
}

RadioButton& App::radio(std::string text, int group, bool checked) {
    RadioButton& widget = add<RadioButton>(std::move(text), group, checked);
    widget.setStyle(radioStyle());
    widget.setPreferredSize({420.0f, 28.0f});
    return widget;
}

void App::close() {
    window_->close();
}

int App::run() {
    window_->show();
    return application_->exec();
}

int run(std::string title,
        int width,
        int height,
        const std::function<void(App&)>& build) {
    App app(width, height, std::move(title));
    if (build) {
        build(app);
    }
    return app.run();
}

int run(Window& window, const std::function<void(App&)>& build) {
    App app(window);
    if (build) {
        build(app);
    }
    return app.run();
}

}  // namespace crui
