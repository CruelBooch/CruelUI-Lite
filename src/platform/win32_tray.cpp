#include "crui/tray.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "crui/window.h"
#include "platform/utf8.h"

namespace crui {

namespace {

constexpr UINT kTrayCallbackMessage = WM_APP + 0x331;
constexpr UINT kTrayIconId = 1;
constexpr wchar_t kTrayWindowClass[] = L"CruelUI.TrayIcon";

}  // namespace

class TrayIconImpl {
public:
    explicit TrayIconImpl(Window& window) : window_(window) {
        icon_ = LoadIconW(nullptr, IDI_APPLICATION);
        if (icon_ == nullptr) {
            icon_ = LoadIconW(nullptr, IDI_INFORMATION);
        }

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &TrayIconImpl::windowProc;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = kTrayWindowClass;
        RegisterClassExW(&windowClass);

        hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW,
                                kTrayWindowClass,
                                L"",
                                WS_POPUP,
                                0,
                                0,
                                0,
                                0,
                                nullptr,
                                nullptr,
                                windowClass.hInstance,
                                this);
        taskbarCreatedMessage_ = RegisterWindowMessageW(L"TaskbarCreated");
    }

    ~TrayIconImpl() {
        if (visible_) {
            NOTIFYICONDATAW data = notificationData();
            Shell_NotifyIconW(NIM_DELETE, &data);
            visible_ = false;
        }
        if (ownedIcon_ && icon_ != nullptr) {
            DestroyIcon(icon_);
            icon_ = nullptr;
            ownedIcon_ = false;
        }
        if (hwnd_ != nullptr) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
    }

    bool show() {
        if (hwnd_ == nullptr) {
            return false;
        }
        if (visible_) {
            return true;
        }
        NOTIFYICONDATAW data = notificationData();
        if (Shell_NotifyIconW(NIM_ADD, &data)) {
            visible_ = true;
        }
        return visible_;
    }

    void hide() {
        if (hwnd_ == nullptr || !visible_) {
            return;
        }
        NOTIFYICONDATAW data = notificationData();
        Shell_NotifyIconW(NIM_DELETE, &data);
        visible_ = false;
    }

    bool visible() const {
        return visible_;
    }

    void setTooltip(std::string text) {
        tooltip_ = utf8ToWide(text);
        if (visible_) {
            NOTIFYICONDATAW data = notificationData();
            data.uFlags = NIF_TIP;
            Shell_NotifyIconW(NIM_MODIFY, &data);
        }
    }

    void setIconFile(std::string path) {
        if (path.empty()) {
            return;
        }
        const std::wstring widePath = utf8ToWide(path);
        HICON loaded = static_cast<HICON>(
            LoadImageW(nullptr,
                       widePath.c_str(),
                       IMAGE_ICON,
                       32,
                       32,
                       LR_LOADFROMFILE | LR_DEFAULTSIZE));
        if (loaded == nullptr) {
            return;
        }
        if (ownedIcon_ && icon_ != nullptr) {
            DestroyIcon(icon_);
        }
        icon_ = loaded;
        ownedIcon_ = true;
        if (visible_) {
            NOTIFYICONDATAW data = notificationData();
            data.uFlags = NIF_ICON;
            Shell_NotifyIconW(NIM_MODIFY, &data);
        }
    }

    void setMenu(std::vector<TrayMenuItem> items) {
        menu_ = std::move(items);
    }

    Window& window() const {
        return window_;
    }

private:
    static LRESULT CALLBACK windowProc(HWND hwnd,
                                       UINT message,
                                       WPARAM wParam,
                                       LPARAM lParam) {
        if (message == WM_NCCREATE) {
            auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hwnd,
                              GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(create->lpCreateParams));
            return TRUE;
        }

        auto* self = reinterpret_cast<TrayIconImpl*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self != nullptr) {
            return self->handleMessage(message, wParam, lParam);
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
        if (taskbarCreatedMessage_ != 0 && message == taskbarCreatedMessage_) {
            if (visible_) {
                visible_ = false;
                show();
            }
            return 0;
        }

        if (message == kTrayCallbackMessage) {
            handleNotification(static_cast<UINT>(lParam));
            return 0;
        }

        return DefWindowProcW(hwnd_, message, wParam, lParam);
    }

    void handleNotification(UINT event) {
        switch (event) {
            case WM_LBUTTONUP:
                if (suppressNextClick_) {
                    suppressNextClick_ = false;
                    return;
                }
                if (window_.isVisible()) {
                    window_.hide();
                } else {
                    window_.show();
                }
                return;
            case WM_LBUTTONDBLCLK:
                suppressNextClick_ = true;
                window_.show();
                return;
            case WM_RBUTTONUP:
                showMenu();
                return;
            default:
                return;
        }
    }

    void showMenu() {
        HMENU menu = CreatePopupMenu();
        if (menu == nullptr) {
            return;
        }

        std::vector<std::size_t> commandToItem;
        int commandId = 1;
        for (std::size_t index = 0; index < menu_.size(); ++index) {
            const TrayMenuItem& item = menu_[index];
            if (item.separator) {
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                continue;
            }

            UINT flags = MF_STRING;
            if (item.checked) {
                flags |= MF_CHECKED;
            }
            if (!item.enabled) {
                flags |= MF_GRAYED;
            }
            const std::wstring label = utf8ToWide(item.label);
            AppendMenuW(menu, flags, commandId, label.c_str());
            commandToItem.push_back(index);
            ++commandId;
        }

        if (commandToItem.empty()) {
            AppendMenuW(menu, MF_STRING, 1, L"Show / Hide");
            commandToItem.push_back(static_cast<std::size_t>(-1));
        }

        POINT point{};
        GetCursorPos(&point);
        SetForegroundWindow(hwnd_);
        const int command =
            TrackPopupMenu(menu,
                           TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                           point.x,
                           point.y,
                           0,
                           hwnd_,
                           nullptr);
        PostMessageW(hwnd_, WM_NULL, 0, 0);

        std::function<void()> callback;
        if (command > 0 &&
            static_cast<std::size_t>(command - 1) < commandToItem.size()) {
            const std::size_t index = commandToItem[static_cast<std::size_t>(command - 1)];
            if (index == static_cast<std::size_t>(-1)) {
                callback = [this] {
                    if (window_.isVisible()) {
                        window_.hide();
                    } else {
                        window_.show();
                    }
                };
            } else {
                callback = menu_[index].onClick;
            }
        }
        DestroyMenu(menu);

        if (callback) {
            callback();
        }
    }

    NOTIFYICONDATAW notificationData() const {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = hwnd_;
        data.uID = kTrayIconId;
        data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        data.uCallbackMessage = kTrayCallbackMessage;
        data.hIcon = icon_;
        if (!tooltip_.empty()) {
            wcsncpy_s(data.szTip, tooltip_.c_str(), _TRUNCATE);
        }
        return data;
    }

    Window& window_;
    HWND hwnd_ = nullptr;
    HICON icon_ = nullptr;
    bool ownedIcon_ = false;
    bool visible_ = false;
    bool suppressNextClick_ = false;
    UINT taskbarCreatedMessage_ = 0;
    std::wstring tooltip_ = L"CruelUI Lite";
    std::vector<TrayMenuItem> menu_;
};

TrayIcon::TrayIcon(Window& window)
    : impl_(std::make_unique<TrayIconImpl>(window)) {}

TrayIcon::~TrayIcon() = default;

bool TrayIcon::show() {
    return impl_->show();
}

void TrayIcon::hide() {
    impl_->hide();
}

bool TrayIcon::visible() const {
    return impl_->visible();
}

void TrayIcon::setTooltip(std::string text) {
    impl_->setTooltip(std::move(text));
}

void TrayIcon::setIconFile(std::string path) {
    impl_->setIconFile(std::move(path));
}

void TrayIcon::setMenu(std::vector<TrayMenuItem> items) {
    impl_->setMenu(std::move(items));
}

Window& TrayIcon::window() const {
    return impl_->window();
}

}  // namespace crui
