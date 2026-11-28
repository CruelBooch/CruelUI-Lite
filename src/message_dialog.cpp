#include "crui/message_dialog.h"

#include <algorithm>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "crui/layout.h"
#include "crui/popup.h"
#include "crui/theme.h"
#include "crui/widgets.h"
#include "crui/window.h"

namespace crui {
namespace {

class DialogCard final : public Panel {
public:
    void animateIn(const Rect& target) {
        target_ = target;
        setBounds(target);
        if (!animationsEnabled()) {
            return;
        }
        setBounds(target.x, target.y + 12.0f, target.width, target.height);
        animation_.start(0.0f, 1.0f, 0.18f, Easing::EaseOutCubic);
        if (animation_.running()) {
            requestAnimation();
        }
    }

    bool onAnimationFrame(float deltaSeconds) override {
        if (!animation_.running()) {
            return false;
        }
        animation_.tick(deltaSeconds);
        const float t = animation_.value();
        setBounds(target_.x,
                  target_.y + 12.0f * (1.0f - t),
                  target_.width,
                  target_.height);
        if (!animation_.running()) {
            setBounds(target_);
        }
        return animation_.running();
    }

private:
    Rect target_;
    Animation animation_;
};

struct DialogState {
    DialogCallback callback;
    Window* parent = nullptr;
    bool modal = true;
    bool handled = false;
    bool parentWasMinimized = false;
};

// There is intentionally no internal event loop. A modal independent dialog
// disables the owner natively; a non-modal one leaves it interactive.
std::unordered_map<Window*, std::shared_ptr<Window>>& dialogWindows() {
    static std::unordered_map<Window*, std::shared_ptr<Window>> windows;
    return windows;
}

std::vector<std::shared_ptr<Window>>& retiredDialogs() {
    static std::vector<std::shared_ptr<Window>> windows;
    return windows;
}

void retireDialog(Window* window) {
    auto& active = dialogWindows();
    auto it = active.find(window);
    if (it == active.end()) {
        return;
    }
    // Move the owner into the retired list instead of destroying the Window
    // from inside its own closed.emit() signal.
    retiredDialogs().push_back(std::move(it->second));
    active.erase(it);
}

Label* addLabel(Widget& parent,
                StackLayout& layout,
                std::string text,
                float size,
                int weight,
                Color color,
                float height,
                bool wrap = false) {
    auto* label = parent.addChild<Label>(std::move(text), size, weight);
    label->setColor(color);
    label->setWrap(wrap);
    label->setPreferredSize({360.0f, height});
    layout.add(*label);
    return label;
}

ButtonStyle primaryStyle() {
    ButtonStyle style;
    style.background = Theme::colors().accent;
    style.hoverBackground = Color::hex(0x7AA2FF);
    style.pressedBackground = Color::hex(0x3F6FE0);
    style.textColor = Color::white();
    style.cornerRadius = 8.0f;
    style.font.size = 12.0f;
    return style;
}

ButtonStyle secondaryStyle() {
    ButtonStyle style;
    style.background = Color::hex(0x17233A);
    style.hoverBackground = Color::hex(0x1D2B47);
    style.pressedBackground = Color::hex(0x223352);
    style.textColor = Color::hex(0xD6E2F5);
    style.borderColor = Color::hex(0x1E2B42);
    style.borderWidth = 1.0f;
    style.cornerRadius = 8.0f;
    style.font.size = 12.0f;
    return style;
}

void populateContent(Widget& parent,
                     StackLayout& layout,
                     std::string title,
                     std::string message,
                     DialogButtons buttons,
                     std::function<void(DialogResult)> finish) {
    if (!title.empty()) {
        addLabel(parent, layout, std::move(title), 18.0f, 650,
                 Theme::colors().text, 26.0f);
    }
    addLabel(parent,
             layout,
             std::move(message),
             12.0f,
             400,
             Theme::colors().textMuted,
             52.0f,
             true);

    auto* spacer = parent.addChild<Widget>();
    spacer->setPreferredSize({1.0f, 1.0f});
    spacer->setDragTransparent(true);
    layout.add(*spacer, 1.0f);

    auto* actionRow = parent.addChild<Panel>();
    actionRow->setPreferredSize({1.0f, 38.0f});
    actionRow->setBackground(Color::transparent());
    layout.add(*actionRow);
    auto* actionLayout = actionRow->setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 8.0f, Insets{});

    auto* actionSpacer = actionRow->addChild<Widget>();
    actionSpacer->setPreferredSize({1.0f, 1.0f});
    actionLayout->add(*actionSpacer, 1.0f);

    auto addButton = [&](const char* text, DialogResult result, bool primary) {
        auto* button = actionRow->addChild<Button>(text);
        button->setPreferredSize({100.0f, 36.0f});
        button->setStyle(primary ? primaryStyle() : secondaryStyle());
        actionLayout->add(*button);
        button->clicked.connect([finish, result] {
            if (finish) {
                finish(result);
            }
        });
    };

    switch (buttons) {
        case DialogButtons::OkCancel:
            addButton("取消", DialogResult::Cancel, false);
            addButton("确定", DialogResult::Ok, true);
            break;
        case DialogButtons::YesNo:
            addButton("否", DialogResult::No, false);
            addButton("是", DialogResult::Yes, true);
            break;
        case DialogButtons::Ok:
        default:
            addButton("确定", DialogResult::Ok, true);
            break;
    }
}

void showInWindow(Window& window,
                  std::string title,
                  std::string message,
                  const MessageDialogOptions& options,
                  DialogCallback callback) {
    auto* popup = window.addChild<Popup>();
    popup->setBackground(Color::hex(0x000000, options.blur ? 0.36f : 0.52f));
    popup->setCloseOnOutsideClick(false);
    popup->setFocusPolicy(FocusPolicy::StrongFocus);
    if (options.blur) {
        // DWM cannot blur a child region; use Acrylic for the host while the
        // overlay is open, then restore the previous material on close.
        const BackdropMaterial previous = window.backdropMaterial();
        window.setBackdropMaterial(BackdropMaterial::Acrylic);
        popup->closed.connect([&window, previous] {
            window.setBackdropMaterial(previous);
        });
    }

    const float width = std::min(430.0f, std::max(260.0f, window.width() - 48.0f));
    const float height = 214.0f;
    const float x = std::max(0.0f, (window.width() - width) * 0.5f);
    const float y = std::max(0.0f, (window.height() - height) * 0.5f);

    auto* card = popup->addChild<DialogCard>();
    card->animateIn({x, y, width, height});
    card->setBackground(Theme::colors().surface.withAlpha(options.blur ? 0.88f : 1.0f));
    card->setBorder(Theme::colors().border, 1.0f);
    card->setCornerRadius(14.0f);

    auto finish = [callback = std::move(callback), popup](DialogResult result) {
        if (callback) {
            callback(result);
        }
        popup->close();
    };
    auto* cardLayout = card->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 10.0f, Insets{20.0f, 18.0f, 20.0f, 16.0f});
    populateContent(*card, *cardLayout, std::move(title), std::move(message),
                    options.buttons, std::move(finish));

    popup->open({0.0f, 0.0f, window.width(), window.height()}, true);
}

void showIndependent(Window& parent,
                     std::string title,
                     std::string message,
                     const MessageDialogOptions& options,
                     DialogCallback callback) {
    // Destroy closed dialogs only between show calls, never from inside a
    // Window::closed signal.
    retiredDialogs().clear();

    WindowOptions windowOptions;
    windowOptions.minimizeButton = false;
    windowOptions.maximizeButton = false;
    windowOptions.closeButton = false;
    windowOptions.themeButton = false;
    windowOptions.sizeLocked = true;
    windowOptions.backdrop = options.blur ? BackdropMaterial::Acrylic
                                         : BackdropMaterial::None;

    auto dialog = std::make_shared<Window>(
        400, 190, title, windowOptions);
    // A frameless dialog: the whole customer area is the dialog surface, so
    // the Acrylic tint and content read as one piece.
    dialog->setBackground(options.blur ? Theme::colors().window.withAlpha(0.74f)
                                      : Theme::colors().window);
    dialog->setTitleBarHeight(0.0f);
    // The frameless window has its own content close button; remove the native
    // system menu so DWM does not draw a second caption X. Non-interactive
    // content areas act as a native drag handle.
    dialog->setSystemMenuEnabled(false);
    dialog->setClientDragEnabled(true);
    dialog->setOwner(parent);

    auto state = std::make_shared<DialogState>();
    state->callback = std::move(callback);
    state->parent = &parent;
    state->modal = options.modal;
    state->parentWasMinimized = parent.isMinimized();

    Window* raw = dialog.get();
    auto finish = [state, raw](DialogResult result) {
        if (state->handled) {
            return;
        }
        state->handled = true;
        if (state->callback) {
            state->callback(result);
        }
        // Re-enable the owner before the dialog is destroyed. Leaving the
        // owner disabled during WM_DESTROY is what can make the shell
        // minimize it on some systems.
        if (state->modal && state->parent != nullptr) {
            state->parent->setNativeEnabled(true);
        }
        raw->close();
    };

    auto* layout = dialog->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 8.0f, Insets{18.0f, 14.0f, 42.0f, 14.0f});
    populateContent(*dialog, *layout, std::move(title), std::move(message),
                    options.buttons, finish);

    ButtonStyle closeStyle;
    closeStyle.background = Color::transparent();
    closeStyle.hoverBackground = Theme::colors().surface.withAlpha(0.38f);
    closeStyle.pressedBackground = Theme::colors().surface.withAlpha(0.54f);
    closeStyle.textColor = Theme::colors().textMuted;
    closeStyle.font.family = "Segoe MDL2 Assets";
    closeStyle.font.size = 11.0f;
    closeStyle.cornerRadius = 6.0f;
    auto* close = dialog->addChild<Button>(u8"\uE711");
    close->setStyle(closeStyle);
    close->setBounds({dialog->width() - 34.0f, 8.0f, 26.0f, 26.0f});
    close->clicked.connect([finish] { finish(DialogResult::Cancel); });

    dialog->closed.connect([raw, state] {
        if (!state->handled) {
            state->handled = true;
            if (state->callback) {
                state->callback(DialogResult::Cancel);
            }
        }
        if (state->modal && state->parent != nullptr) {
            state->parent->setNativeEnabled(true);
            // A disabled owned window can be minimized by the shell when the
            // owner is re-enabled; only undo that if we did not intentionally
            // open from an already-minimized parent. Do it after the close
            // message has fully settled.
            if (!state->parentWasMinimized) {
                state->parent->restoreIfMinimizedDeferred();
            }
        }
        retireDialog(raw);
    });

    dialogWindows()[raw] = dialog;
    if (options.modal) {
        parent.setNativeEnabled(false);
    }
    dialog->show();
}

}  // namespace

void MessageDialog::show(Window& window,
                         std::string title,
                         std::string message,
                         DialogButtons buttons,
                         DialogCallback callback) {
    MessageDialogOptions options;
    options.buttons = buttons;
    show(window, std::move(title), std::move(message), options, std::move(callback));
}

void MessageDialog::show(Window& window,
                         std::string title,
                         std::string message,
                         const MessageDialogOptions& options,
                         DialogCallback callback) {
    if (options.independentWindow) {
        showIndependent(window, std::move(title), std::move(message), options,
                        std::move(callback));
    } else {
        showInWindow(window, std::move(title), std::move(message), options,
                     std::move(callback));
    }
}

}  // namespace crui
