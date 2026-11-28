#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "crui/application.h"
#include "crui/layout.h"
#include "crui/window.h"

namespace crui {

class Button;
class CheckBox;
class Label;
class ProgressBar;
class RadioButton;
class Slider;
class TextBox;
class TextEdit;
class ToggleSwitch;

// A small, opinionated facade for the common single-column window.
//
// Use crui::run() for the shortest path:
//
//   return crui::run("Hello", 520, 300, [](crui::App& app) {
//       app.title("Hello");
//       app.button("Click me", [] {});
//   });
//
// For custom layout or extra widgets use app.window() / app.layout() or add<T>().
class App {
public:
    // Owns Application + Window.
    App(int width, int height, std::string title);

    // Uses an already-created Window. An Application must have been created
    // first, because Window captures DPI/COM state at construction time.
    explicit App(Window& window);

    ~App() = default;

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    Window& window() { return *window_; }
    StackLayout& layout() { return *layout_; }

    Label& title(std::string text);
    Label& text(std::string text);
    Label& label(std::string text, float fontSize = 13.0f, int weight = 400);

    Button& button(std::string text, std::function<void()> onClick = {});
    TextBox& input(std::string placeholder = {});
    TextEdit& textArea(std::string text = {});
    CheckBox& checkBox(std::string text, bool checked = false);
    ToggleSwitch& toggle(std::string text, bool checked = false);
    Slider& slider(float value = 0.5f);
    ProgressBar& progress(float value = 0.0f);
    RadioButton& radio(std::string text, int group = 0, bool checked = false);

    template <typename T, typename... Args>
    T& add(Args&&... args) {
        T* widget = window_->addChild<T>(std::forward<Args>(args)...);
        layout_->add(*widget);
        return *widget;
    }

    void close();
    int run();

private:
    void initialize(float minimumWidth, float minimumHeight);

    std::unique_ptr<Application> ownedApplication_;
    std::unique_ptr<Window> ownedWindow_;
    Application* application_ = nullptr;
    Window* window_ = nullptr;
    StackLayout* layout_ = nullptr;
};

// Constructs an App, lets the callback build the UI, shows the window and
// enters the message loop. The callback is optional.
int run(std::string title,
        int width,
        int height,
        const std::function<void(App&)>& build = {});

// Manual-Window variant. The caller keeps both the Application and Window
// alive; the Application must be constructed before the Window.
int run(Window& window, const std::function<void(App&)>& build = {});

}  // namespace crui
