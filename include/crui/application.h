#pragma once

namespace crui {

class Win32Host;

class Application {
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int exec();
    void quit(int exitCode = 0);

    void setQuitOnLastWindowClosed(bool value) { quitOnLastWindowClosed_ = value; }
    bool quitOnLastWindowClosed() const { return quitOnLastWindowClosed_; }

    static Application* instance() { return instance_; }

private:
    friend class Win32Host;

    static void notifyWindowCreated();
    static void notifyWindowDestroyed();

    static Application* instance_;

    bool comInitialized_ = false;
    bool quitOnLastWindowClosed_ = true;
    int windowCount_ = 0;
};

}  // namespace crui
