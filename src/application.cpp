#include "crui/application.h"

#include <windows.h>
#include <objbase.h>

#include <mutex>

namespace crui {

namespace {
std::once_flag g_dpiAwarenessOnce;
}

Application* Application::instance_ = nullptr;

Application::Application() {
    std::call_once(g_dpiAwarenessOnce, [] {
        // Per-monitor v2 keeps DIPs crisp when the window moves between
        // monitors. If the process has a manifest that already opted in this
        // call simply fails; that is harmless.
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    });

    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    comInitialized_ = SUCCEEDED(hr);
    instance_ = this;
}

Application::~Application() {
    if (instance_ == this) {
        instance_ = nullptr;
    }
    if (comInitialized_) {
        CoUninitialize();
    }
}

int Application::exec() {
    MSG message{};
    int result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (result == -1) {
        return 1;
    }
    return static_cast<int>(message.wParam);
}

void Application::quit(int exitCode) {
    PostQuitMessage(exitCode);
}

void Application::notifyWindowCreated() {
    if (instance_ != nullptr) {
        ++instance_->windowCount_;
    }
}

void Application::notifyWindowDestroyed() {
    if (instance_ == nullptr) {
        return;
    }
    if (instance_->windowCount_ > 0) {
        --instance_->windowCount_;
    }
    if (instance_->windowCount_ == 0 && instance_->quitOnLastWindowClosed_) {
        PostQuitMessage(0);
    }
}

}  // namespace crui
