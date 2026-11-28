#include "platform/win32_host.h"

#include <dwmapi.h>
#include <imm.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "crui/application.h"
#include "crui/window.h"
#include "platform/utf8.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

#ifndef WCA_ACCENT_POLICY
#define WCA_ACCENT_POLICY 19
#endif

namespace crui {

namespace {

enum class SystemBackdrop {
    Auto = 0,
    None = 1,
    Mica = 2,
    Acrylic = 3,
    MicaAlt = 4,
};

enum class AccentState {
    Disabled = 0,
    EnableGradient = 1,
    EnableTransparentGradient = 2,
    EnableBlurBehind = 3,
    EnableAcrylicBlurBehind = 4,
};

struct AccentPolicy {
    AccentState state;
    DWORD flags;
    DWORD gradientColor;
    DWORD animationId;
};

struct WindowCompositionAttributeData {
    DWORD attribute;
    PVOID data;
    SIZE_T size;
};

using SetWindowCompositionAttributeFn =
    BOOL(WINAPI*)(HWND, WindowCompositionAttributeData*);

SetWindowCompositionAttributeFn compositionAttributeFn() {
    static SetWindowCompositionAttributeFn function = [] {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32 == nullptr) {
            return static_cast<SetWindowCompositionAttributeFn>(nullptr);
        }
        return reinterpret_cast<SetWindowCompositionAttributeFn>(
            GetProcAddress(user32, "SetWindowCompositionAttribute"));
    }();
    return function;
}

}  // namespace

namespace {

constexpr UINT kFrameMessage = WM_APP + 1;
constexpr UINT kRestoreMessage = WM_APP + 2;

constexpr wchar_t kWindowClass[] = L"CruelUI.Lite.Window";
std::once_flag g_windowClassOnce;

bool ctrlDown() {
    return (GetKeyState(VK_CONTROL) & 0x8000) != 0;
}
bool shiftDown() {
    return (GetKeyState(VK_SHIFT) & 0x8000) != 0;
}
bool altDown() {
    return (GetKeyState(VK_MENU) & 0x8000) != 0;
}

Key keyFromVirtualKey(WPARAM key) {
    if (key >= 'A' && key <= 'Z') {
        return static_cast<Key>(static_cast<int>(Key::A) + static_cast<int>(key - 'A'));
    }
    if (key >= '0' && key <= '9') {
        return static_cast<Key>(static_cast<int>(Key::Num0) + static_cast<int>(key - '0'));
    }
    if (key >= VK_F1 && key <= VK_F12) {
        return static_cast<Key>(static_cast<int>(Key::F1) + static_cast<int>(key - VK_F1));
    }

    switch (key) {
        case VK_TAB:
            return Key::Tab;
        case VK_RETURN:
            return Key::Enter;
        case VK_ESCAPE:
            return Key::Escape;
        case VK_SPACE:
            return Key::Space;
        case VK_BACK:
            return Key::Backspace;
        case VK_DELETE:
            return Key::Delete;
        case VK_INSERT:
            return Key::Insert;
        case VK_LEFT:
            return Key::Left;
        case VK_RIGHT:
            return Key::Right;
        case VK_UP:
            return Key::Up;
        case VK_DOWN:
            return Key::Down;
        case VK_HOME:
            return Key::Home;
        case VK_END:
            return Key::End;
        case VK_PRIOR:
            return Key::PageUp;
        case VK_NEXT:
            return Key::PageDown;
        default:
            return Key::Unknown;
    }
}

void setMenuItemState(HMENU menu, UINT item, bool enabled) {
    MENUITEMINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = MIIM_STATE;
    info.fState = enabled ? MF_ENABLED : MF_DISABLED;
    SetMenuItemInfoW(menu, item, FALSE, &info);
}

LPCWSTR cursorResource(Cursor cursor) {
    switch (cursor) {
        case Cursor::Hand:
            return IDC_HAND;
        case Cursor::IBeam:
            return IDC_IBEAM;
        case Cursor::SizeHorizontal:
            return IDC_SIZEWE;
        case Cursor::SizeVertical:
            return IDC_SIZENS;
        case Cursor::Cross:
            return IDC_CROSS;
        case Cursor::Arrow:
        case Cursor::Default:
        default:
            return IDC_ARROW;
    }
}

HICON loadModuleIcon(int size) {
    HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                                               MAKEINTRESOURCEW(1),
                                               IMAGE_ICON,
                                               size,
                                               size,
                                               LR_DEFAULTCOLOR));
    if (icon == nullptr) {
        icon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    return icon;
}

}  // namespace

void Win32Host::registerWindowClass() {
    std::call_once(g_windowClassOnce, [] {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
        windowClass.lpfnWndProc = &Win32Host::windowProc;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hIcon = loadModuleIcon(32);
        windowClass.hIconSm = loadModuleIcon(16);
        windowClass.hbrBackground = nullptr;
        windowClass.lpszClassName = kWindowClass;
        RegisterClassExW(&windowClass);
    });
}

Win32Host::Win32Host(Window* owner, int width, int height, const std::string& title)
    : owner_(owner), dpi_(static_cast<float>(GetDpiForSystem())) {
    if (dpi_ <= 0.0f) {
        dpi_ = 96.0f;
    }

    registerWindowClass();

    const int widthDip = std::max(1, width);
    const int heightDip = std::max(1, height);
    int pixelWidth = std::max(1, static_cast<int>(std::lround(widthDip * dpi_ / 96.0f)));
    int pixelHeight = std::max(1, static_cast<int>(std::lround(heightDip * dpi_ / 96.0f)));

    // Keep the native thick frame/snap styles but omit WS_CAPTION. The top
    // client strip becomes the custom caption; the left/right/bottom frame is
    // preserved for native resizing and DWM shadow.
    const DWORD style = WS_THICKFRAME | WS_SYSMENU | WS_MAXIMIZEBOX | WS_MINIMIZEBOX;
    // The client is presented through DirectComposition so DWM backdrop
    // materials can show through transparent pixels.
    const DWORD exStyle = WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP;
    const UINT dpi = static_cast<UINT>(dpi_);
    const int frameX = GetSystemMetricsForDpi(SM_CXFRAME, dpi) +
                       GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    const int frameY = GetSystemMetricsForDpi(SM_CYFRAME, dpi) +
                       GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    // Client insets: left/right/bottom frame, but the top is extended into the
    // caption strip. Add exactly those insets to keep the requested client size.
    pixelWidth = std::max(1, pixelWidth + frameX * 2);
    pixelHeight = std::max(1, pixelHeight + frameY);

    const std::wstring wideTitle = utf8ToWide(title);
    hwnd_ = CreateWindowExW(exStyle,
                            kWindowClass,
                            wideTitle.c_str(),
                            style,
                            CW_USEDEFAULT,
                            CW_USEDEFAULT,
                            pixelWidth,
                            pixelHeight,
                            nullptr,
                            nullptr,
                            GetModuleHandleW(nullptr),
                            this);
    if (hwnd_ == nullptr) {
        throw std::runtime_error("CreateWindowExW failed");
    }

    // Force the first WM_NCCALCSIZE now that the window exists.
    SetWindowPos(hwnd_,
                 nullptr,
                 0,
                 0,
                 0,
                 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER |
                     SWP_NOACTIVATE | SWP_FRAMECHANGED);

    counted_ = true;
    Application::notifyWindowCreated();
    applyBackdrop();
    centerWindow();
}

Win32Host::~Win32Host() {
    stopAnimation();
    owner_ = nullptr;
    painter_.detach();
    if (hwnd_ != nullptr) {
        HWND window = hwnd_;
        hwnd_ = nullptr;
        DestroyWindow(window);
    }
}

void Win32Host::detach() {
    owner_ = nullptr;
}

void Win32Host::show() {
    if (hwnd_ == nullptr) {
        return;
    }
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    focusNative();
}

void Win32Host::hide() {
    if (hwnd_ != nullptr) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void Win32Host::close() {
    if (hwnd_ != nullptr) {
        forceClose_ = true;
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    }
}

void Win32Host::invalidate() {
    if (hwnd_ != nullptr) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void Win32Host::invalidate(const Rect& rect) {
    if (hwnd_ == nullptr) {
        return;
    }
    const float scale = dpi_ / 96.0f;
    RECT native{
        static_cast<LONG>(std::floor(rect.x * scale)),
        static_cast<LONG>(std::floor(rect.y * scale)),
        static_cast<LONG>(std::ceil((rect.x + rect.width) * scale)),
        static_cast<LONG>(std::ceil((rect.y + rect.height) * scale))};
    InvalidateRect(hwnd_, &native, FALSE);
}

void Win32Host::requestAnimation() {
    if (hwnd_ == nullptr || frameThreadRunning_.load()) {
        return;
    }

    // DwmFlush is the actual composition clock. Running it on a small worker
    // thread avoids WM_TIMER coalescing and 15.6ms timer granularity; the UI
    // thread only receives coalesced frame messages and paints.
    framePending_.store(false);
    frameThreadRunning_.store(true);
    frameThread_ = std::thread([this] {
        while (frameThreadRunning_.load()) {
            if (FAILED(DwmFlush())) {
                Sleep(1);
            }
            if (!frameThreadRunning_.load()) {
                break;
            }
            if (!framePending_.exchange(true)) {
                if (PostMessageW(hwnd_, kFrameMessage, 0, 0) == 0) {
                    framePending_.store(false);
                }
            }
        }
    });
}

void Win32Host::stopAnimation() {
    frameThreadRunning_.store(false);
    if (frameThread_.joinable()) {
        frameThread_.join();
    }
    framePending_.store(false);
}

bool Win32Host::isVisible() const {
    return hwnd_ != nullptr && IsWindowVisible(hwnd_) != FALSE;
}

void Win32Host::setCloseToTray(bool enabled) {
    closeToTray_ = enabled;
}

bool Win32Host::closeToTray() const {
    return closeToTray_;
}

void Win32Host::setTitle(const std::string& title) {
    if (hwnd_ != nullptr) {
        SetWindowTextW(hwnd_, utf8ToWide(title).c_str());
    }
}

void Win32Host::setBackdropMaterial(BackdropMaterial material) {
    backdropMaterial_ = material;
    applyBackdrop();
}

void Win32Host::applyBackdrop() {
    if (hwnd_ == nullptr) {
        return;
    }

    SystemBackdrop type = SystemBackdrop::None;
    switch (backdropMaterial_) {
        case BackdropMaterial::Acrylic:
            type = SystemBackdrop::Acrylic;
            break;
        case BackdropMaterial::Mica:
            type = SystemBackdrop::Mica;
            break;
        case BackdropMaterial::MicaAlt:
            type = SystemBackdrop::MicaAlt;
            break;
        case BackdropMaterial::None:
        default:
            type = SystemBackdrop::None;
            break;
    }

    const int value = static_cast<int>(type);
    const HRESULT hr = DwmSetWindowAttribute(
        hwnd_, DWMWA_SYSTEMBACKDROP_TYPE, &value, sizeof(value));

    MARGINS margins{};
    if (backdropMaterial_ != BackdropMaterial::None) {
        margins = {-1, -1, -1, -1};
    }
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    // Windows 10 fallback. Mica is approximated with acrylic there.
    auto* setAttribute = compositionAttributeFn();
    if (FAILED(hr) && backdropMaterial_ != BackdropMaterial::None) {
        if (setAttribute != nullptr) {
            AccentPolicy policy{};
            policy.state = AccentState::EnableAcrylicBlurBehind;
            policy.flags = 2;
            policy.gradientColor = 0x99101828;
            WindowCompositionAttributeData data{};
            data.attribute = WCA_ACCENT_POLICY;
            data.data = &policy;
            data.size = sizeof(policy);
            setAttribute(hwnd_, &data);
        }
    } else if (backdropMaterial_ == BackdropMaterial::None &&
               setAttribute != nullptr) {
        AccentPolicy policy{};
        policy.state = AccentState::Disabled;
        WindowCompositionAttributeData data{};
        data.attribute = WCA_ACCENT_POLICY;
        data.data = &policy;
        data.size = sizeof(policy);
        setAttribute(hwnd_, &data);
    }

    if (painter_.ready()) {
        painter_.setTransparentBackground(
            backdropMaterial_ != BackdropMaterial::None);
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void Win32Host::setMinimumSize(Size size) {
    minimumSize_ = size;
    if (hwnd_ != nullptr) {
        SetWindowPos(hwnd_,
                     nullptr,
                     0,
                     0,
                     0,
                     0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
}

void Win32Host::setDarkTitleBar(bool enabled) {
    if (hwnd_ == nullptr) {
        return;
    }

    const BOOL value = enabled ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd_,
                                     DWMWA_USE_IMMERSIVE_DARK_MODE,
                                     &value,
                                     sizeof(value)))) {
        // Older Windows 10 builds use attribute 19.
        DwmSetWindowAttribute(hwnd_, 19, &value, sizeof(value));
    }
}

void Win32Host::setCaptionButtons(bool minimize, bool maximize, bool close) {
    (void)close;
    if (hwnd_ == nullptr) {
        return;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
    style &= ~(WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    if (minimize) {
        style |= WS_MINIMIZEBOX;
    }
    if (maximize) {
        style |= WS_MAXIMIZEBOX;
    }
    SetWindowLongPtrW(hwnd_, GWL_STYLE, style);

    if (!maximize && IsZoomed(hwnd_)) {
        ShowWindow(hwnd_, SW_RESTORE);
    }
    SetWindowPos(hwnd_,
                 nullptr,
                 0,
                 0,
                 0,
                 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                     SWP_FRAMECHANGED);
}

void Win32Host::setSizeLocked(bool locked) {
    if (sizeLocked_ == locked) {
        return;
    }
    sizeLocked_ = locked;
    if (sizeLocked_ && hwnd_ != nullptr && IsZoomed(hwnd_)) {
        ShowWindow(hwnd_, SW_RESTORE);
    }
}

void Win32Host::setWindowIcon(std::uintptr_t icon) {
    if (hwnd_ == nullptr) {
        return;
    }
    HICON handle = reinterpret_cast<HICON>(icon);
    if (handle == nullptr) {
        handle = loadModuleIcon(32);
    }
    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(handle));
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(handle));
}

void Win32Host::minimize() {
    if (hwnd_ != nullptr) {
        ShowWindow(hwnd_, SW_MINIMIZE);
    }
}

void Win32Host::restoreNative() {
    if (hwnd_ != nullptr) {
        ShowWindow(hwnd_, SW_RESTORE);
    }
}

void Win32Host::requestRestoreIfMinimized() {
    if (hwnd_ != nullptr) {
        PostMessageW(hwnd_, kRestoreMessage, 0, 0);
    }
}

bool Win32Host::isMinimized() const {
    return hwnd_ != nullptr && IsIconic(hwnd_) != FALSE;
}

void Win32Host::setSystemMenuEnabled(bool enabled) {
    if (hwnd_ == nullptr) {
        return;
    }
    LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
    if (enabled) {
        style |= WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    } else {
        style &= ~static_cast<LONG_PTR>(WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    }
    SetWindowLongPtrW(hwnd_, GWL_STYLE, style);
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                     SWP_FRAMECHANGED);
}

void Win32Host::toggleMaximize() {
    if (hwnd_ == nullptr || sizeLocked_) {
        return;
    }
    ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
}

bool Win32Host::isMaximized() const {
    return hwnd_ != nullptr && IsZoomed(hwnd_) != FALSE;
}

Size Win32Host::measureText(std::string_view text, const Font& font) {
    return painter_.measureText(text, font);
}

std::string Win32Host::clipboardText() const {
    if (hwnd_ == nullptr || !OpenClipboard(hwnd_)) {
        return {};
    }

    std::string result;
    HANDLE handle = GetClipboardData(CF_UNICODETEXT);
    if (handle != nullptr) {
        const auto* text = static_cast<const wchar_t*>(GlobalLock(handle));
        if (text != nullptr) {
            result = wideToUtf8(text);
            GlobalUnlock(handle);
        }
    }
    CloseClipboard();
    return result;
}

bool Win32Host::setClipboardText(std::string_view text) {
    if (hwnd_ == nullptr || !OpenClipboard(hwnd_)) {
        return false;
    }

    EmptyClipboard();
    const std::wstring wide = utf8ToWide(text);
    const SIZE_T bytes = (wide.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory == nullptr) {
        CloseClipboard();
        return false;
    }

    void* destination = GlobalLock(memory);
    if (destination == nullptr) {
        GlobalFree(memory);
        CloseClipboard();
        return false;
    }
    std::memcpy(destination, wide.c_str(), bytes);
    GlobalUnlock(memory);

    if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr) {
        GlobalFree(memory);
        CloseClipboard();
        return false;
    }

    CloseClipboard();
    return true;
}

void Win32Host::updateImePosition() {
    if (hwnd_ == nullptr || owner_ == nullptr || updatingImePosition_) {
        return;
    }

    const Rect caret = owner_->imeCaretRect();
    if (caret.width <= 0.0f || caret.height <= 0.0f) {
        return;
    }

    HIMC context = ImmGetContext(hwnd_);
    if (context == nullptr) {
        return;
    }

    updatingImePosition_ = true;
    struct ResetFlag {
        bool& flag;
        ~ResetFlag() { flag = false; }
    } reset{updatingImePosition_};

    // IMM composition/candidate coordinates are client pixels, even for
    // per-monitor-DPI windows. The widget reports DIP, so convert here.
    const float scale = dpi_ / 96.0f;
    const int left = static_cast<int>(std::lround(caret.x * scale));
    const int top = static_cast<int>(std::lround(caret.y * scale));
    const int right =
        static_cast<int>(std::lround((caret.x + caret.width) * scale));
    const int bottom =
        static_cast<int>(std::lround((caret.y + caret.height) * scale));

    COMPOSITIONFORM composition{};
    composition.dwStyle = CFS_POINT;
    composition.ptCurrentPos = POINT{left, top};
    composition.rcArea = RECT{0, 0, 0, 0};
    ImmSetCompositionWindow(context, &composition);

    CANDIDATEFORM candidate{};
    candidate.dwIndex = 0;
    candidate.dwStyle = CFS_EXCLUDE;
    candidate.ptCurrentPos = POINT{left, top};
    candidate.rcArea = RECT{left, top, right, bottom};
    ImmSetCandidateWindow(context, &candidate);

    ImmReleaseContext(hwnd_, context);
}

void Win32Host::captureMouse(bool capture) {
    if (hwnd_ == nullptr) {
        return;
    }
    if (capture && !mouseCaptured_) {
        SetCapture(hwnd_);
        mouseCaptured_ = true;
    } else if (!capture && mouseCaptured_) {
        mouseCaptured_ = false;
        ReleaseCapture();
    }
}

void Win32Host::focusNative() {
    if (hwnd_ != nullptr && GetFocus() != hwnd_) {
        SetFocus(hwnd_);
    }
}

void Win32Host::setOwnerWindow(HWND owner) {
    if (hwnd_ != nullptr) {
        SetWindowLongPtrW(hwnd_, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
    }
}

void Win32Host::setNativeEnabled(bool enabled) {
    if (hwnd_ != nullptr) {
        EnableWindow(hwnd_, enabled ? TRUE : FALSE);
    }
}

void Win32Host::syncClientSize() {
    updateClientSize();
}

void Win32Host::updateDpi() {
    if (hwnd_ == nullptr) {
        return;
    }
    const UINT dpi = GetDpiForWindow(hwnd_);
    if (dpi > 0) {
        dpi_ = static_cast<float>(dpi);
    }
}

void Win32Host::updateClientSize() {
    if (hwnd_ == nullptr) {
        return;
    }

    updateDpi();
    RECT client{};
    if (!GetClientRect(hwnd_, &client)) {
        return;
    }
    const UINT pixelWidth = static_cast<UINT>(std::max<LONG>(0, client.right - client.left));
    const UINT pixelHeight = static_cast<UINT>(std::max<LONG>(0, client.bottom - client.top));
    if (pixelWidth == 0 || pixelHeight == 0) {
        return;
    }

    if (painter_.ready()) {
        painter_.resize(pixelWidth, pixelHeight, dpi_);
    }

    if (owner_ != nullptr) {
        const float scale = 96.0f / dpi_;
        owner_->handleHostResize(static_cast<float>(pixelWidth) * scale,
                                 static_cast<float>(pixelHeight) * scale);
    }
}

void Win32Host::paint() {
    if (hwnd_ == nullptr) {
        return;
    }

    PAINTSTRUCT paintStruct{};
    HDC dc = BeginPaint(hwnd_, &paintStruct);
    if (dc == nullptr) {
        return;
    }

    RECT client{};
    GetClientRect(hwnd_, &client);
    const UINT pixelWidth = static_cast<UINT>(std::max<LONG>(0, client.right - client.left));
    const UINT pixelHeight = static_cast<UINT>(std::max<LONG>(0, client.bottom - client.top));

    if (pixelWidth > 0 && pixelHeight > 0 && owner_ != nullptr) {
        if (!painter_.ready()) {
            painter_.attach(hwnd_, pixelWidth, pixelHeight, dpi_);
            painter_.setTransparentBackground(
                backdropMaterial_ != BackdropMaterial::None);
        }
        const float scale = 96.0f / dpi_;
        Rect dirty{0.0f, 0.0f,
                   static_cast<float>(pixelWidth) * scale,
                   static_cast<float>(pixelHeight) * scale};
        if (paintStruct.rcPaint.left < paintStruct.rcPaint.right &&
            paintStruct.rcPaint.top < paintStruct.rcPaint.bottom) {
            dirty = Rect{static_cast<float>(paintStruct.rcPaint.left) * scale,
                         static_cast<float>(paintStruct.rcPaint.top) * scale,
                         static_cast<float>(paintStruct.rcPaint.right -
                                            paintStruct.rcPaint.left) * scale,
                         static_cast<float>(paintStruct.rcPaint.bottom -
                                            paintStruct.rcPaint.top) * scale};
        }
        const bool partial =
            backdropMaterial_ == BackdropMaterial::None &&
            (dirty.x > 0.0f || dirty.y > 0.0f ||
             dirty.width < static_cast<float>(pixelWidth) * scale ||
             dirty.height < static_cast<float>(pixelHeight) * scale);
        if (painter_.ready() &&
            painter_.beginFrame(owner_->background(), partial ? &dirty : nullptr)) {
            owner_->paintClient(painter_, dirty);
            if (!painter_.endFrame()) {
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        } else {
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }

    EndPaint(hwnd_, &paintStruct);
}

void Win32Host::updateCursor() {
    if (hwnd_ == nullptr || owner_ == nullptr) {
        return;
    }

    POINT screenPoint{};
    if (!GetCursorPos(&screenPoint)) {
        return;
    }
    POINT clientPoint = screenPoint;
    ScreenToClient(hwnd_, &clientPoint);
    const Cursor cursor = owner_->cursorAt(clientToDip(clientPoint));
    SetCursor(LoadCursorW(nullptr, cursorResource(cursor)));
}

void Win32Host::centerWindow() {
    if (hwnd_ == nullptr) {
        return;
    }

    RECT windowRect{};
    if (!GetWindowRect(hwnd_, &windowRect)) {
        return;
    }

    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    const HMONITOR monitor = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    if (monitor == nullptr || !GetMonitorInfoW(monitor, &monitorInfo)) {
        return;
    }

    const RECT& work = monitorInfo.rcWork;
    const int width = windowRect.right - windowRect.left;
    const int height = windowRect.bottom - windowRect.top;
    const int x = work.left + std::max(0, static_cast<int>(((work.right - work.left) - width) / 2));
    const int y = work.top + std::max(0, static_cast<int>(((work.bottom - work.top) - height) / 2));
    SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

Point Win32Host::clientToDip(POINT point) const {
    const float scale = 96.0f / (dpi_ > 0.0f ? dpi_ : 96.0f);
    return {static_cast<float>(point.x) * scale, static_cast<float>(point.y) * scale};
}

Point Win32Host::mousePositionDip(LPARAM lParam) const {
    POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    return clientToDip(point);
}

LRESULT CALLBACK Win32Host::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* createStruct = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = static_cast<Win32Host*>(createStruct->lpCreateParams);
        if (self != nullptr) {
            self->hwnd_ = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
    }

    auto* self = reinterpret_cast<Win32Host*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCDESTROY) {
        const LRESULT result = DefWindowProcW(hwnd, message, wParam, lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        if (self != nullptr) {
            self->hwnd_ = nullptr;
        }
        return result;
    }
    if (self != nullptr) {
        return self->handleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT Win32Host::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_NCCREATE:
        case WM_CREATE:
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_NCCALCSIZE:
            if (wParam == FALSE) {
                return DefWindowProcW(hwnd_, message, wParam, lParam);
            }
            {
                // Keep the native left/right/bottom resize frame, but let the
                // client extend into the top caption strip. Window 10 no longer
                // draws a visible frame, so this keeps DWM shadow and native
                // hit-testing without DwmExtendFrameIntoClientArea.
                const UINT dpi = GetDpiForWindow(hwnd_);
                const int frameX = GetSystemMetricsForDpi(SM_CXFRAME, dpi);
                const int frameY = GetSystemMetricsForDpi(SM_CYFRAME, dpi);
                const int padding = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
                RECT* client = &params->rgrc[0];
                client->left += frameX + padding;
                client->right -= frameX + padding;
                client->bottom -= frameY + padding;
                if (IsZoomed(hwnd_)) {
                    client->top += frameY + padding;
                }
            }
            return 0;

        case WM_NCRBUTTONUP:
            if (wParam == HTCAPTION) {
                POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                HMENU menu = GetSystemMenu(hwnd_, FALSE);
                if (menu != nullptr) {
                    const bool maximized = IsZoomed(hwnd_) != FALSE;
                    setMenuItemState(menu, SC_RESTORE, maximized);
                    setMenuItemState(menu, SC_MOVE, !maximized);
                    setMenuItemState(menu, SC_SIZE, !maximized && !sizeLocked_);
                    setMenuItemState(menu, SC_MINIMIZE, true);
                    setMenuItemState(menu, SC_MAXIMIZE, !maximized && !sizeLocked_);
                    setMenuItemState(menu, SC_CLOSE, true);
                    SetForegroundWindow(hwnd_);
                    const int command = TrackPopupMenu(menu,
                                                       TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                                       point.x,
                                                       point.y,
                                                       0,
                                                       hwnd_,
                                                       nullptr);
                    if (command != 0) {
                        PostMessageW(hwnd_, WM_SYSCOMMAND, static_cast<WPARAM>(command), 0);
                    }
                }
                return 0;
            }
            break;

        case WM_NCHITTEST: {
            // Preserve the native resize frame hit-testing unless size is locked.
            if (!sizeLocked_) {
                const LRESULT hit = DefWindowProcW(hwnd_, message, wParam, lParam);
                switch (hit) {
                    case HTNOWHERE:
                    case HTRIGHT:
                    case HTLEFT:
                    case HTTOPLEFT:
                    case HTTOP:
                    case HTTOPRIGHT:
                    case HTBOTTOMRIGHT:
                    case HTBOTTOM:
                    case HTBOTTOMLEFT:
                        return hit;
                    default:
                        break;
                }
            }

            POINT clientPoint{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd_, &clientPoint);

            if (!sizeLocked_ && owner_ != nullptr &&
                owner_->titleBarPartAt(clientToDip(clientPoint)) ==
                    Window::TitleBarPart::Maximize) {
                return HTMAXBUTTON;
            }
            if (owner_ != nullptr &&
                owner_->titleBarPartAt(clientToDip(clientPoint)) ==
                    Window::TitleBarPart::Theme) {
                return HTCLIENT;
            }

            // The top resize strip is inside the extended top client area.
            const UINT dpi = GetDpiForWindow(hwnd_);
            const int frameY = GetSystemMetricsForDpi(SM_CYFRAME, dpi);
            const int padding = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            if (!sizeLocked_ && !IsZoomed(hwnd_) && clientPoint.y > 0 &&
                clientPoint.y < frameY + padding) {
                return HTTOP;
            }

            if (owner_ != nullptr &&
                owner_->titleBarPartAt(clientToDip(clientPoint)) !=
                    Window::TitleBarPart::None) {
                return HTCAPTION;
            }

            if (owner_ != nullptr &&
                owner_->clientDragAt(clientToDip(clientPoint))) {
                return HTCAPTION;
            }

            return HTCLIENT;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            paint();
            return 0;

        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                updateClientSize();
                updateImePosition();
            }
            return 0;

        case kFrameMessage:
            framePending_.store(false);
            if (owner_ != nullptr) {
                owner_->handleHostAnimationTick();
            }
            // WM_PAINT is a low-priority message; force the frame out now.
            UpdateWindow(hwnd_);
            return 0;

        case kRestoreMessage:
            if (IsIconic(hwnd_)) {
                ShowWindow(hwnd_, SW_RESTORE);
            }
            return 0;

        case WM_MOVE:
            updateImePosition();
            return 0;

        case WM_SETFOCUS:
            if (owner_ != nullptr) {
                owner_->updateImePosition();
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_ACTIVATE:
            if (owner_ != nullptr) {
                const bool active = LOWORD(wParam) != WA_INACTIVE;
                owner_->handleHostActivate(active);
                if (active) {
                    owner_->updateImePosition();
                }
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_DPICHANGED: {
            const UINT newDpi = HIWORD(wParam);
            if (newDpi > 0) {
                dpi_ = static_cast<float>(newDpi);
            }
            const auto* suggested = reinterpret_cast<const RECT*>(lParam);
            if (suggested != nullptr) {
                SetWindowPos(hwnd_,
                             nullptr,
                             suggested->left,
                             suggested->top,
                             suggested->right - suggested->left,
                             suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            updateClientSize();
            if (owner_ != nullptr) {
                owner_->handleHostDpiChanged();
            }
            updateImePosition();
            return 0;
        }

        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            if (info != nullptr && sizeLocked_) {
                RECT windowRect{};
                if (GetWindowRect(hwnd_, &windowRect)) {
                    const LONG width = windowRect.right - windowRect.left;
                    const LONG height = windowRect.bottom - windowRect.top;
                    info->ptMinTrackSize.x = width;
                    info->ptMinTrackSize.y = height;
                    info->ptMaxTrackSize.x = width;
                    info->ptMaxTrackSize.y = height;
                }
                return 0;
            }
            if (info != nullptr && (minimumSize_.width > 0.0f || minimumSize_.height > 0.0f)) {
                const int pixelWidth = std::max(
                    1, static_cast<int>(std::lround(minimumSize_.width * dpi_ / 96.0f)));
                const int pixelHeight = std::max(
                    1, static_cast<int>(std::lround(minimumSize_.height * dpi_ / 96.0f)));
                const UINT dpi = static_cast<UINT>(dpi_);
                const int frameX = GetSystemMetricsForDpi(SM_CXFRAME, dpi) +
                                   GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                const int frameY = GetSystemMetricsForDpi(SM_CYFRAME, dpi) +
                                   GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                info->ptMinTrackSize.x = std::max<LONG>(
                    info->ptMinTrackSize.x, pixelWidth + frameX * 2);
                info->ptMinTrackSize.y = std::max<LONG>(
                    info->ptMinTrackSize.y, pixelHeight + frameY);
            }
            return 0;
        }

        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                updateCursor();
                return TRUE;
            }
            break;

        case WM_MOUSEMOVE:
            if (!trackingLeave_) {
                TRACKMOUSEEVENT track{};
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE;
                track.hwndTrack = hwnd_;
                TrackMouseEvent(&track);
                trackingLeave_ = true;
            }
            if (owner_ != nullptr) {
                owner_->handleHostMouseMove(mousePositionDip(lParam));
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_MOUSELEAVE:
            trackingLeave_ = false;
            if (owner_ != nullptr) {
                owner_->handleHostMouseLeave();
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_NCMOUSEMOVE: {
            if (!trackingNcLeave_) {
                TRACKMOUSEEVENT track{};
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE | TME_NONCLIENT;
                track.hwndTrack = hwnd_;
                TrackMouseEvent(&track);
                trackingNcLeave_ = true;
            }
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd_, &point);
            if (owner_ != nullptr) {
                owner_->handleHostTitleBarNcMouseMove(clientToDip(point));
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);
        }

        case WM_NCMOUSELEAVE:
            trackingNcLeave_ = false;
            if (owner_ != nullptr) {
                owner_->handleHostMouseLeave();
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_NCLBUTTONDOWN: {
            if (owner_ != nullptr) {
                POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ScreenToClient(hwnd_, &point);
                const Window::TitleBarPart part =
                    owner_->titleBarPartAt(clientToDip(point));
                if (part == Window::TitleBarPart::Minimize ||
                    part == Window::TitleBarPart::Maximize ||
                    part == Window::TitleBarPart::Close) {
                    owner_->handleHostTitleBarNcMouseDown(clientToDip(point));
                    return 0;
                }
            }
            break;
        }

        case WM_NCLBUTTONUP: {
            if (owner_ != nullptr) {
                POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ScreenToClient(hwnd_, &point);
                const Window::TitleBarPart part =
                    owner_->titleBarPartAt(clientToDip(point));
                if (part == Window::TitleBarPart::Minimize ||
                    part == Window::TitleBarPart::Maximize ||
                    part == Window::TitleBarPart::Close ||
                    owner_->titleBarPressed_ != Window::TitleBarPart::None) {
                    owner_->handleHostTitleBarNcMouseUp(clientToDip(point));
                    return 0;
                }
            }
            break;
        }

        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            SetFocus(hwnd_);
            if (owner_ != nullptr) {
                owner_->handleHostMouseDown(
                    mousePositionDip(lParam), MouseButton::Left, ctrlDown(), shiftDown(), altDown());
            }
            return 0;

        case WM_LBUTTONUP:
            if (owner_ != nullptr) {
                owner_->handleHostMouseUp(
                    mousePositionDip(lParam), MouseButton::Left, ctrlDown(), shiftDown(), altDown());
            }
            return 0;

        case WM_RBUTTONDOWN:
            SetFocus(hwnd_);
            if (owner_ != nullptr) {
                owner_->handleHostMouseDown(
                    mousePositionDip(lParam), MouseButton::Right, ctrlDown(), shiftDown(), altDown());
            }
            return 0;

        case WM_RBUTTONUP:
            if (owner_ != nullptr) {
                owner_->handleHostMouseUp(
                    mousePositionDip(lParam), MouseButton::Right, ctrlDown(), shiftDown(), altDown());
            }
            return 0;

        case WM_MBUTTONDOWN:
            SetFocus(hwnd_);
            if (owner_ != nullptr) {
                owner_->handleHostMouseDown(
                    mousePositionDip(lParam), MouseButton::Middle, ctrlDown(), shiftDown(), altDown());
            }
            return 0;

        case WM_MBUTTONUP:
            if (owner_ != nullptr) {
                owner_->handleHostMouseUp(
                    mousePositionDip(lParam), MouseButton::Middle, ctrlDown(), shiftDown(), altDown());
            }
            return 0;

        case WM_MOUSEWHEEL: {
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd_, &point);
            const float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / 120.0f;
            if (owner_ != nullptr) {
                owner_->handleHostWheel(
                    clientToDip(point), delta, ctrlDown(), shiftDown(), altDown());
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (owner_ != nullptr) {
                owner_->handleHostKeyDown(keyFromVirtualKey(wParam),
                                          (lParam & (1 << 30)) != 0,
                                          ctrlDown(),
                                          shiftDown(),
                                          altDown());
            }
            return 0;
        }

        case WM_KEYUP:
            if (owner_ != nullptr) {
                owner_->handleHostKeyUp(keyFromVirtualKey(wParam),
                                        (lParam & (1 << 30)) != 0,
                                        ctrlDown(),
                                        shiftDown(),
                                        altDown());
            }
            return 0;

        case WM_CHAR: {
            if (owner_ == nullptr) {
                return 0;
            }
            const char32_t character = static_cast<char32_t>(wParam);
            if (character >= 0xD800 && character <= 0xDBFF) {
                pendingHighSurrogate_ = character;
                return 0;
            }
            if (character >= 0xDC00 && character <= 0xDFFF) {
                if (pendingHighSurrogate_ != 0) {
                    const char32_t combined =
                        0x10000 + ((pendingHighSurrogate_ - 0xD800) << 10) +
                        (character - 0xDC00);
                    pendingHighSurrogate_ = 0;
                    owner_->handleHostTextInput(combined);
                }
                return 0;
            }
            if (pendingHighSurrogate_ != 0) {
                owner_->handleHostTextInput(pendingHighSurrogate_);
                pendingHighSurrogate_ = 0;
            }
            owner_->handleHostTextInput(character);
            return 0;
        }

        case WM_IME_STARTCOMPOSITION:
            updateImePosition();
            if (owner_ != nullptr) {
                owner_->handleHostImeEndComposition();
            }
            return 0;

        case WM_IME_ENDCOMPOSITION:
            if (owner_ != nullptr) {
                owner_->handleHostImeEndComposition();
            }
            return 0;

        case WM_IME_NOTIFY:
            if (wParam == IMN_OPENCANDIDATE) {
                updateImePosition();
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);

        case WM_IME_COMPOSITION: {
            if (owner_ == nullptr) {
                return 0;
            }
            updateImePosition();
            HIMC context = ImmGetContext(hwnd_);
            if (context == nullptr) {
                return 0;
            }

            const auto readString = [context](DWORD type) {
                const LONG bytes =
                    ImmGetCompositionStringW(context, type, nullptr, 0);
                if (bytes <= 0) {
                    return std::wstring{};
                }
                std::wstring result(
                    static_cast<std::size_t>(bytes) / sizeof(wchar_t), L'\0');
                ImmGetCompositionStringW(context, type, result.data(), bytes);
                return result;
            };

            if ((lParam & GCS_RESULTSTR) != 0) {
                const std::wstring result = readString(GCS_RESULTSTR);
                for (std::size_t index = 0; index < result.size(); ++index) {
                    std::uint32_t codepoint = result[index];
                    if (codepoint >= 0xD800 && codepoint <= 0xDBFF &&
                        index + 1 < result.size()) {
                        const std::uint32_t low = result[index + 1];
                        if (low >= 0xDC00 && low <= 0xDFFF) {
                            codepoint = 0x10000 + ((codepoint - 0xD800) << 10) +
                                        (low - 0xDC00);
                            ++index;
                        }
                    }
                    owner_->handleHostTextInput(static_cast<char32_t>(codepoint));
                }
                owner_->handleHostImeEndComposition();
            } else if ((lParam & GCS_COMPSTR) != 0) {
                owner_->handleHostImeComposition(wideToUtf8(readString(GCS_COMPSTR)));
            }

            ImmReleaseContext(hwnd_, context);
            return 0;
        }

        case WM_CAPTURECHANGED:
            if (mouseCaptured_) {
                mouseCaptured_ = false;
                if (owner_ != nullptr) {
                    owner_->handleHostCaptureLost();
                }
            }
            return 0;

        case WM_SYSCOMMAND:
            if (sizeLocked_) {
                const WPARAM command = wParam & 0xFFF0;
                if (command == SC_SIZE || command == SC_MAXIMIZE) {
                    return 0;
                }
            }
            break;

        case WM_CLOSE:
            if (closeToTray_ && !forceClose_) {
                ShowWindow(hwnd_, SW_HIDE);
                return 0;
            }
            DestroyWindow(hwnd_);
            return 0;

        case WM_DESTROY:
            stopAnimation();
            hwnd_ = nullptr;
            trackingLeave_ = false;
            mouseCaptured_ = false;
            if (counted_) {
                counted_ = false;
                Application::notifyWindowDestroyed();
            }
            if (owner_ != nullptr) {
                owner_->handleHostDestroyed();
            }
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

}  // namespace crui
