#pragma once

#include <functional>
#include <string>

namespace crui {

class Window;

enum class DialogButtons { Ok, OkCancel, YesNo };
enum class DialogResult { Ok, Cancel, Yes, No };

using DialogCallback = std::function<void(DialogResult)>;

struct MessageDialogOptions {
    DialogButtons buttons = DialogButtons::Ok;
    // Independent creates a separate native top-level window.
    bool independentWindow = false;
    // Modal disables the parent while an independent window is open; the
    // in-window implementation is always an overlay.
    bool modal = true;
    // Acrylic backdrop for independent windows. In-window dialogs use a
    // translucent scrim/card fallback (DWM cannot blur a child region).
    bool blur = false;
};

// Asynchronous message dialog. The callback runs after the button is pressed;
// closing an independent window with its close button reports Cancel.
class MessageDialog {
public:
    static void show(Window& window,
                     std::string title,
                     std::string message,
                     DialogButtons buttons = DialogButtons::Ok,
                     DialogCallback callback = {});
    static void show(Window& window,
                     std::string title,
                     std::string message,
                     const MessageDialogOptions& options,
                     DialogCallback callback = {});
};

}  // namespace crui
