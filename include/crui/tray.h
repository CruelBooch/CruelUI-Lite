#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace crui {

class Window;
class TrayIconImpl;

struct TrayMenuItem {
    std::string label;
    std::function<void()> onClick;
    bool separator = false;
    bool checked = false;
    bool enabled = true;
};

// One system tray icon tied to a Window. It owns a hidden native message
// window, so it must be destroyed before the Window it references.
class TrayIcon {
public:
    explicit TrayIcon(Window& window);
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool show();
    void hide();
    bool visible() const;

    void setTooltip(std::string text);
    void setIconFile(std::string path);
    void setMenu(std::vector<TrayMenuItem> items);

    Window& window() const;

private:
    std::unique_ptr<TrayIconImpl> impl_;
};

}  // namespace crui
