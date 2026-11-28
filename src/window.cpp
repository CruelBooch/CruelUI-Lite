#include "crui/window.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "crui/overlay.h"
#include "crui/painter.h"
#include "crui/popup.h"
#include "crui/theme.h"
#include "platform/win32_host.h"

namespace crui {

namespace {

Color mix(Color from, Color to, float amount) {
    const float t = std::clamp(amount, 0.0f, 1.0f);
    return {from.r + (to.r - from.r) * t,
            from.g + (to.g - from.g) * t,
            from.b + (to.b - from.b) * t,
            from.a + (to.a - from.a) * t};
}

std::string tooltipFor(Widget* widget) {
    for (Widget* current = widget; current != nullptr; current = current->parent()) {
        if (!current->tooltip().empty()) {
            return current->tooltip();
        }
    }
    return {};
}

float luminance(const Color& color) {
    return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

TitleBarStyle autoTitleBarStyle(const Color& background) {
    const bool dark = luminance(background) < 0.45f;
    TitleBarStyle style;
    style.background = dark ? mix(background, Color::white(), 0.045f)
                            : mix(background, Color::white(), 0.72f);
    style.topBorder = dark ? mix(background, Color::black(), 0.45f)
                           : mix(background, Color::black(), 0.20f);
    style.border = dark ? mix(background, Color::white(), 0.12f)
                        : mix(background, Color::black(), 0.10f);
    style.text = dark ? Color::hex(0xE7EEFB) : Color::hex(0x0F172A);
    style.inactiveText = dark ? Color::hex(0x7C8AA5) : Color::hex(0x94A3B8);
    style.iconBackground = dark ? Color::hex(0x5B8CFF) : Color::hex(0x2563EB);
    style.iconText = Color::white();
    style.buttonHover = dark ? mix(background, Color::white(), 0.08f)
                             : mix(background, Color::black(), 0.05f);
    style.buttonPressed = dark ? mix(background, Color::white(), 0.13f)
                               : mix(background, Color::black(), 0.10f);
    style.closeHover = Color::hex(0xE5484D);
    style.closePressed = Color::hex(0xC93A3F);
    style.closeGlyph = Color::white();
    return style;
}

std::uintptr_t loadDefaultWindowIcon() {
    HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                                               MAKEINTRESOURCEW(1),
                                               IMAGE_ICON,
                                               0,
                                               0,
                                               LR_DEFAULTCOLOR));
    if (icon == nullptr) {
        icon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    return reinterpret_cast<std::uintptr_t>(icon);
}

}  // namespace

Window::Window(int width, int height, std::string title, WindowOptions options)
    : options_(options),
      icon_(options.icon != 0 ? options.icon : loadDefaultWindowIcon()),
      title_(std::move(title)) {
    window_ = this;
    sizeLocked_ = options_.sizeLocked;
    titleBarStyle_ = autoTitleBarStyle(background_);
    host_ = std::make_unique<Win32Host>(this, width, height, title_);
    backdropMaterial_ = options_.backdrop;
    host_->setBackdropMaterial(backdropMaterial_);
    host_->setSizeLocked(sizeLocked_);
    host_->setCaptionButtons(options_.minimizeButton,
                             options_.maximizeButton && !sizeLocked_,
                             options_.closeButton);
    host_->setWindowIcon(icon_);
    host_->syncClientSize();
    themeListener_ = Theme::addListener([this] {
        if (Theme::hasCustomShape()) {
            setTitleBarHeight(Theme::shape().titleBarHeight);
        }
        invalidate();
        setDarkTitleBar(Theme::isDark());
    });
}

Window::~Window() {
    Theme::removeListener(themeListener_);
    activePopup_ = nullptr;
    focused_ = nullptr;
    hovered_ = nullptr;
    captured_ = nullptr;
    if (host_) {
        host_->detach();
        host_.reset();
    }
}

void Window::show() {
    if (host_) {
        host_->show();
    }
}

void Window::hide() {
    if (host_) {
        host_->hide();
    }
}

void Window::close() {
    if (host_) {
        host_->close();
    }
}

bool Window::isVisible() const {
    return host_ && host_->isVisible();
}

void Window::setCloseToTray(bool enabled) {
    if (host_) {
        host_->setCloseToTray(enabled);
    }
}

bool Window::closeToTray() const {
    return host_ && host_->closeToTray();
}

void Window::setOwner(Window& owner) {
    if (host_ != nullptr && owner.host_ != nullptr) {
        host_->setOwnerWindow(owner.host_->nativeHandle());
    }
}

void Window::setNativeEnabled(bool enabled) {
    if (host_ != nullptr) {
        host_->setNativeEnabled(enabled);
    }
}

void Window::setSystemMenuEnabled(bool enabled) {
    if (host_ != nullptr) {
        host_->setSystemMenuEnabled(enabled);
    }
}

bool Window::clientDragAt(Point windowPosition) const {
    if (!clientDragEnabled_) {
        return false;
    }
    Widget* target = const_cast<Window*>(this)->hitTest(windowPosition);
    if (target == nullptr) {
        return false;
    }
    return target == this || target->dragTransparent();
}

void Window::setTitle(std::string title) {
    title_ = std::move(title);
    if (host_) {
        host_->setTitle(title_);
    }
    invalidate();
}

void Window::setBackground(Color color) {
    background_ = color;
    if (autoTitleBarStyle_) {
        titleBarStyle_ = autoTitleBarStyle(background_);
    }
    invalidate();
}

void Window::setBackdropMaterial(BackdropMaterial material) {
    if (backdropMaterial_ == material) {
        return;
    }
    backdropMaterial_ = material;
    if (host_) {
        host_->setBackdropMaterial(material);
    }
    invalidate();
}

void Window::setTitleBarHeight(float height) {
    const float clamped = std::max(0.0f, height);
    if (titleBarHeight_ == clamped) {
        return;
    }
    titleBarHeight_ = clamped;
    relayout();
    invalidate();
}

void Window::setTitleBarStyle(const TitleBarStyle& style) {
    titleBarStyle_ = style;
    titleBarStyle_.buttonWidth = std::clamp(style.buttonWidth, 28.0f, 80.0f);
    autoTitleBarStyle_ = false;
    invalidate();
}

bool Window::captionButtonVisible(CaptionButton button) const {
    switch (button) {
        case CaptionButton::Minimize:
            return options_.minimizeButton;
        case CaptionButton::Maximize:
            return options_.maximizeButton && !sizeLocked_;
        case CaptionButton::Close:
            return options_.closeButton;
        case CaptionButton::Theme:
            return options_.themeButton;
    }
    return false;
}

void Window::setCaptionButtonVisible(CaptionButton button, bool visible) {
    bool* field = nullptr;
    switch (button) {
        case CaptionButton::Minimize:
            field = &options_.minimizeButton;
            break;
        case CaptionButton::Maximize:
            field = &options_.maximizeButton;
            break;
        case CaptionButton::Close:
            field = &options_.closeButton;
            break;
        case CaptionButton::Theme:
            field = &options_.themeButton;
            break;
    }
    if (field == nullptr || *field == visible) {
        return;
    }
    *field = visible;
    if (host_) {
        host_->setCaptionButtons(options_.minimizeButton,
                                 options_.maximizeButton && !sizeLocked_,
                                 options_.closeButton);
    }
    invalidate();
}

Rect Window::titleBarRect() const {
    return {0.0f, 0.0f, width(), std::min(titleBarHeight_, height())};
}

Rect Window::captionButtonRect(CaptionButton button) const {
    const float buttonWidth = std::clamp(titleBarStyle_.buttonWidth, 28.0f, 80.0f);
    const float barHeight = std::min(titleBarHeight_, height());
    float right = width();
    const CaptionButton order[] = {CaptionButton::Close, CaptionButton::Maximize,
                                   CaptionButton::Minimize, CaptionButton::Theme};
    for (const CaptionButton candidate : order) {
        if (!captionButtonVisible(candidate)) {
            continue;
        }
        if (candidate == button) {
            return {right - buttonWidth, 0.0f, buttonWidth, barHeight};
        }
        right -= buttonWidth;
    }
    return {};
}

void Window::setTitleBarPainter(TitleBarPainter painter) {
    titleBarPainter_ = std::move(painter);
    invalidate();
}

void Window::clearTitleBarPainter() {
    titleBarPainter_ = {};
    invalidate();
}

void Window::setCaptionButtonHandler(CaptionButtonHandler handler) {
    captionButtonHandler_ = std::move(handler);
}

void Window::setIcon(std::uintptr_t icon) {
    icon_ = icon != 0 ? icon : loadDefaultWindowIcon();
    if (host_) {
        host_->setWindowIcon(icon_);
    }
    invalidate();
}

void Window::openPopup(Popup& popup) {
    if (activePopup_ != nullptr && activePopup_ != &popup) {
        activePopup_->close();
    }
    activePopup_ = &popup;
    popup.raise();
    invalidate();
}

void Window::closePopup(Popup& popup) {
    if (activePopup_ == &popup) {
        activePopup_ = nullptr;
        invalidate();
    }
}

void Window::minimize() {
    if (host_) {
        host_->minimize();
    }
}

void Window::restore() {
    if (host_) {
        host_->restoreNative();
    }
}

void Window::restoreIfMinimizedDeferred() {
    if (host_) {
        host_->requestRestoreIfMinimized();
    }
}

void Window::toggleMaximize() {
    if (host_) {
        host_->toggleMaximize();
    }
}

bool Window::isMaximized() const {
    return host_ && host_->isMaximized();
}

bool Window::isMinimized() const {
    return host_ && host_->isMinimized();
}

Size Window::measureText(std::string_view text, const Font& font) {
    return host_ ? host_->measureText(text, font) : Size{};
}

std::string Window::clipboardText() const {
    return host_ ? host_->clipboardText() : std::string{};
}

bool Window::setClipboardText(std::string_view text) {
    return host_ && host_->setClipboardText(text);
}

void Window::updateImePosition() {
    if (host_ != nullptr) {
        host_->updateImePosition();
    }
}

Rect Window::imeCaretRect() {
    return focused_ != nullptr ? focused_->imeCaretRect() : Rect{};
}

void Window::setMinimumSize(Size size) {
    minimumSize_ = {std::max(0.0f, size.width), std::max(0.0f, size.height)};
    if (host_) {
        host_->setMinimumSize(minimumSize_);
    }
}

void Window::setSizeLocked(bool locked) {
    if (sizeLocked_ == locked) {
        return;
    }
    sizeLocked_ = locked;
    options_.sizeLocked = locked;
    if (host_) {
        host_->setSizeLocked(locked);
        host_->setCaptionButtons(options_.minimizeButton,
                                 options_.maximizeButton && !sizeLocked_,
                                 options_.closeButton);
    }
    invalidate();
}

void Window::setDarkTitleBar(bool enabled) {
    darkTitleBar_ = enabled;
    if (host_) {
        host_->setDarkTitleBar(enabled);
    }
}

void Window::invalidate() {
    if (host_) {
        host_->invalidate();
    }
}

void Window::invalidate(const Rect& rect) {
    if (host_) {
        host_->invalidate(rect);
    }
}

void Window::requestAnimation() {
    if (host_ == nullptr) {
        return;
    }
    animationRequested_ = true;
    if (!animationActive_) {
        animationActive_ = true;
        lastAnimationTick_ = std::chrono::steady_clock::now();
        host_->requestAnimation();
    }
}

void Window::handleHostAnimationTick() {
    if (!animationActive_) {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    float delta = std::chrono::duration<float>(now - lastAnimationTick_).count();
    lastAnimationTick_ = now;
    delta = std::clamp(delta, 0.0f, 0.1f);

    animationRequested_ = false;
    const bool active = tickAnimations(delta);
    invalidate();

    if (!active && !animationRequested_) {
        animationActive_ = false;
        if (host_ != nullptr) {
            host_->stopAnimation();
        }
    }
}

void Window::setFocusWidget(Widget* widget) {
    Widget* target = widget;
    if (target != nullptr &&
        (target->window() != this || !isEffectivelyUsable(target) ||
         !target->focusable())) {
        target = nullptr;
    }
    if (target == focused_) {
        return;
    }

    Widget* previous = focused_;
    focused_ = target;

    if (previous != nullptr) {
        previous->focused_ = false;
        previous->onFocusOut();
        previous->invalidate();
    }
    if (focused_ != nullptr) {
        focused_->focused_ = true;
        focused_->onFocusIn();
        focused_->invalidate();
        if (host_) {
            host_->focusNative();
        }
    }
}

void Window::focusNext(bool backward) {
    std::vector<Widget*> focusable;
    for (const auto& child : children_) {
        collectFocusable(child.get(), focusable);
    }

    if (focusable.empty()) {
        setFocusWidget(nullptr);
        return;
    }

    auto it = std::find(focusable.begin(), focusable.end(), focused_);
    if (it == focusable.end()) {
        setFocusWidget(backward ? focusable.back() : focusable.front());
        return;
    }

    const int count = static_cast<int>(focusable.size());
    int index = static_cast<int>(it - focusable.begin());
    index = backward ? (index + count - 1) % count : (index + 1) % count;
    setFocusWidget(focusable[static_cast<std::size_t>(index)]);
}

Rect Window::contentRect() const {
    const float height = std::clamp(titleBarHeight_, 0.0f, this->height());
    return {0.0f, height, width(), std::max(0.0f, this->height() - height)};
}

void Window::onPaint(Painter& painter) {
    // A translucent background is still useful over a DWM backdrop: it lets
    // the blur through while keeping text contrast.
    if (backdropMaterial_ == BackdropMaterial::None || background_.a < 0.999f) {
        painter.fillRect(Rect{0.0f, 0.0f, width(), height()}, background_);
    }
    onPaintTitleBar(painter);
}

void Window::onPaintTitleBar(Painter& painter) {
    if (titleBarHeight_ <= 0.0f || width() <= 0.0f) {
        return;
    }

    if (titleBarPainter_) {
        titleBarPainter_(painter, titleBarRect());
        return;
    }

    const float barHeight = std::min(titleBarHeight_, height());
    const Rect bar{0.0f, 0.0f, width(), barHeight};
    painter.fillRect(bar, titleBarStyle_.background);
    // The native top frame is no longer painted once the client extends into
    // the caption; draw the missing 1px edge ourselves.
    painter.fillRect(Rect{0.0f, 0.0f, width(), 1.0f},
                     active_ ? titleBarStyle_.topBorder
                             : mix(titleBarStyle_.topBorder, titleBarStyle_.background, 0.5f));
    painter.drawLine({0.0f, barHeight - 0.5f},
                     {width(), barHeight - 0.5f},
                     titleBarStyle_.border,
                     1.0f);

    const Color foreground = active_ ? titleBarStyle_.text : titleBarStyle_.inactiveText;

    const float iconSize = std::min(24.0f, std::max(0.0f, barHeight - 12.0f));
    if (iconSize >= 16.0f) {
        const Rect iconRect{18.0f, (barHeight - iconSize) * 0.5f, iconSize, iconSize};
        if (icon_ != 0) {
            painter.drawIcon(icon_, iconRect);
        } else {
            painter.fillRoundRect(iconRect, iconSize * 0.25f, titleBarStyle_.iconBackground);
            TextStyle iconStyle;
            iconStyle.font = titleBarStyle_.iconFont;
            iconStyle.color = titleBarStyle_.iconText;
            iconStyle.align = TextAlign::Center;
            iconStyle.valign = TextVAlign::Middle;
            painter.drawText("C", iconRect, iconStyle);
        }

        if (!title_.empty()) {
            int visibleButtons = 0;
            for (const CaptionButton button : {CaptionButton::Minimize,
                                               CaptionButton::Maximize,
                                               CaptionButton::Close,
                                               CaptionButton::Theme}) {
                if (captionButtonVisible(button)) {
                    ++visibleButtons;
                }
            }
            const float textLeft = iconRect.right() + 12.0f;
            const float textRight =
                width() - titleBarStyle_.buttonWidth * static_cast<float>(visibleButtons) -
                10.0f;
            if (textRight > textLeft) {
                TextStyle titleStyle;
                titleStyle.font = titleBarStyle_.titleFont;
                titleStyle.color = foreground;
                titleStyle.align = TextAlign::Left;
                titleStyle.valign = TextVAlign::Middle;
                titleStyle.ellipsis = true;
                painter.drawText(title_,
                                 Rect{textLeft, 0.0f, textRight - textLeft, barHeight},
                                 titleStyle);
            }
        }
    }

    const TitleBarPart parts[] = {TitleBarPart::Minimize, TitleBarPart::Maximize,
                                  TitleBarPart::Close, TitleBarPart::Theme};
    for (const TitleBarPart part : parts) {
        if ((part == TitleBarPart::Minimize &&
             !captionButtonVisible(CaptionButton::Minimize)) ||
            (part == TitleBarPart::Maximize &&
             !captionButtonVisible(CaptionButton::Maximize)) ||
            (part == TitleBarPart::Close &&
             !captionButtonVisible(CaptionButton::Close)) ||
            (part == TitleBarPart::Theme &&
             !captionButtonVisible(CaptionButton::Theme))) {
            continue;
        }
        const Rect rect = titleBarButtonRect(part);
        const bool hovered = active_ && titleBarHover_ == part;
        const bool pressed = active_ && titleBarPressed_ == part;
        const bool isClose = part == TitleBarPart::Close;

        Color buttonBackground = Color::transparent();
        if (pressed) {
            buttonBackground = isClose ? titleBarStyle_.closePressed
                                       : titleBarStyle_.buttonPressed;
        } else if (hovered) {
            buttonBackground = isClose ? titleBarStyle_.closeHover
                                       : titleBarStyle_.buttonHover;
        }

        if (buttonBackground.visible()) {
            painter.fillRoundRect(Rect{rect.x + 6.0f,
                                       rect.y + 7.0f,
                                       std::max(0.0f, rect.width - 12.0f),
                                       std::max(0.0f, rect.height - 14.0f)},
                                  7.0f,
                                  buttonBackground);
        }

        const Color glyph = (isClose && (hovered || pressed))
                                ? titleBarStyle_.closeGlyph
                                : foreground;
        const float cx = rect.x + rect.width * 0.5f;
        const float cy = rect.y + rect.height * 0.5f;

        if (part == TitleBarPart::Minimize) {
            painter.drawLine({cx - 5.0f, cy + 3.0f}, {cx + 5.0f, cy + 3.0f}, glyph, 1.4f);
        } else if (part == TitleBarPart::Maximize) {
            if (isMaximized()) {
                painter.strokeRoundRect(
                    Rect{cx - 2.0f, cy - 6.0f, 8.0f, 8.0f}, 1.0f, glyph, 1.2f);
                painter.strokeRoundRect(
                    Rect{cx - 6.0f, cy - 2.0f, 8.0f, 8.0f}, 1.0f, glyph, 1.2f);
            } else {
                painter.strokeRoundRect(
                    Rect{cx - 5.0f, cy - 5.0f, 10.0f, 10.0f}, 1.0f, glyph, 1.2f);
            }
        } else if (part == TitleBarPart::Close) {
            painter.drawLine(
                {cx - 4.5f, cy - 4.5f}, {cx + 4.5f, cy + 4.5f}, glyph, 1.4f);
            painter.drawLine(
                {cx + 4.5f, cy - 4.5f}, {cx - 4.5f, cy + 4.5f}, glyph, 1.4f);
        } else if (part == TitleBarPart::Theme) {
            TextStyle themeGlyph;
            themeGlyph.font = titleBarStyle_.iconFont;
            themeGlyph.font.family = "Segoe MDL2 Assets";
            themeGlyph.font.size = std::max(13.0f, titleBarStyle_.iconFont.size);
            themeGlyph.color = glyph;
            themeGlyph.align = TextAlign::Center;
            themeGlyph.valign = TextVAlign::Middle;
            painter.drawText(Theme::isDark() ? u8"\uE706" : u8"\uE708", rect,
                             themeGlyph);
        }
    }
}

Window::TitleBarPart Window::titleBarPartAt(Point windowPosition) const {
    if (windowPosition.y < 0.0f || windowPosition.y >= titleBarHeight_ ||
        windowPosition.x < 0.0f || windowPosition.x >= width()) {
        return TitleBarPart::None;
    }
    if (titleBarButtonRect(TitleBarPart::Close).contains(windowPosition)) {
        return TitleBarPart::Close;
    }
    if (titleBarButtonRect(TitleBarPart::Maximize).contains(windowPosition)) {
        return TitleBarPart::Maximize;
    }
    if (titleBarButtonRect(TitleBarPart::Minimize).contains(windowPosition)) {
        return TitleBarPart::Minimize;
    }
    if (titleBarButtonRect(TitleBarPart::Theme).contains(windowPosition)) {
        return TitleBarPart::Theme;
    }
    return TitleBarPart::Caption;
}

Rect Window::titleBarButtonRect(TitleBarPart part) const {
    switch (part) {
        case TitleBarPart::Close:
            return captionButtonRect(CaptionButton::Close);
        case TitleBarPart::Maximize:
            return captionButtonRect(CaptionButton::Maximize);
        case TitleBarPart::Minimize:
            return captionButtonRect(CaptionButton::Minimize);
        case TitleBarPart::Theme:
            return captionButtonRect(CaptionButton::Theme);
        case TitleBarPart::Caption:
        case TitleBarPart::None:
        default:
            return {};
    }
}

void Window::performTitleBarAction(TitleBarPart part) {
    CaptionButton button = CaptionButton::Close;
    switch (part) {
        case TitleBarPart::Minimize:
            button = CaptionButton::Minimize;
            break;
        case TitleBarPart::Maximize:
            button = CaptionButton::Maximize;
            break;
        case TitleBarPart::Close:
            button = CaptionButton::Close;
            break;
        case TitleBarPart::Theme:
            button = CaptionButton::Theme;
            break;
        case TitleBarPart::Caption:
        case TitleBarPart::None:
            return;
    }

    captionButtonClicked.emit(button);
    if (captionButtonHandler_) {
        captionButtonHandler_(button);
        return;
    }

    switch (button) {
        case CaptionButton::Minimize:
            minimize();
            break;
        case CaptionButton::Maximize:
            toggleMaximize();
            break;
        case CaptionButton::Close:
            close();
            break;
        case CaptionButton::Theme: {
            const Rect themeRect = titleBarButtonRect(TitleBarPart::Theme);
            ThemeRipple::play(
                *this,
                {themeRect.x + themeRect.width * 0.5f,
                 themeRect.y + themeRect.height * 0.5f},
                Theme::requestedMode() == ThemeMode::Dark ? ThemeMode::Light
                                                          : ThemeMode::Dark);
            break;
        }
    }
}

void Window::setDeferredLayout(bool deferred) {
    deferredLayout_ = deferred;
    if (!deferredLayout_) {
        if (layoutPending_) {
            layoutPending_ = false;
            relayout();
            invalidate();
        }
    }
}

void Window::requestLayout() {
    if (layoutPending_) {
        return;
    }
    layoutPending_ = true;
    invalidate();
}

void Window::paintClient(Painter& painter) {
    paintClient(painter, Rect{0.0f, 0.0f, width(), height()});
}

void Window::paintClient(Painter& painter, const Rect& dirty) {
    // Auto-sized children can request another pass while the first layout is
    // running. Drain a few passes before painting, with a hard cap for safety.
    int passes = 0;
    while (layoutPending_ && passes < 8) {
        layoutPending_ = false;
        relayout();
        ++passes;
    }

    painter.save();
    if (!painter.clipRect(dirty)) {
        painter.restore();
        return;
    }
    paintTree(painter);
    painter.restore();
}

void Window::handleHostResize(float width, float height) {
    if (activePopup_ != nullptr) {
        activePopup_->close();
    }
    setBounds(Rect{0.0f, 0.0f, width, height});
}

void Window::handleHostMouseMove(Point position) {
    if (titleBarPressed_ != TitleBarPart::None) {
        titleBarPressed_ = TitleBarPart::None;
    }
    const TitleBarPart titlePart = titleBarPartAt(position);

    if (titleBarPressed_ != TitleBarPart::None) {
        if (titleBarHover_ != titlePart) {
            titleBarHover_ = titlePart;
            invalidate();
        }
        return;
    }

    if (captured_ != nullptr) {
        Tooltip::hide(*this);
        MouseEvent event = makeMouseEvent(captured_, position, MouseButton::None, false, false, false);
        captured_->onMouseMove(event);
        return;
    }

    if (titlePart != TitleBarPart::None) {
        Tooltip::hide(*this);
        if (hovered_ != nullptr) {
            hovered_->onMouseLeave();
            hovered_->invalidate();
            hovered_ = nullptr;
        }
        if (titleBarHover_ != titlePart) {
            titleBarHover_ = titlePart;
            invalidate();
        }
        return;
    }

    if (titleBarHover_ != TitleBarPart::None) {
        titleBarHover_ = TitleBarPart::None;
        invalidate();
    }

    Tooltip::follow(*this, position);
    Widget* target = hitTest(position);
    if (target != hovered_) {
        if (hovered_ != nullptr) {
            hovered_->onMouseLeave();
            hovered_->invalidate();
        }
        hovered_ = target;
        if (hovered_ != nullptr) {
            hovered_->onMouseEnter();
            hovered_->invalidate();
        }
        Tooltip::hide(*this);
        const std::string tooltip = tooltipFor(target);
        if (!tooltip.empty()) {
            Tooltip::show(*this, tooltip, position);
        }
    }

    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        MouseEvent event =
            makeMouseEvent(widget, position, MouseButton::None, false, false, false);
        if (widget->onMouseMove(event)) {
            break;
        }
    }
}

void Window::handleHostTitleBarNcMouseMove(Point position) {
    const TitleBarPart titlePart = titleBarPartAt(position);
    if (titlePart == TitleBarPart::None) {
        if (titleBarHover_ != TitleBarPart::None) {
            titleBarHover_ = TitleBarPart::None;
            invalidate();
        }
        return;
    }

    if (hovered_ != nullptr) {
        hovered_->onMouseLeave();
        hovered_->invalidate();
        hovered_ = nullptr;
    }
    if (titleBarHover_ != titlePart) {
        titleBarHover_ = titlePart;
        invalidate();
    }
    if (titleBarPressed_ != TitleBarPart::None && titleBarPressed_ != titlePart) {
        titleBarPressed_ = TitleBarPart::None;
        invalidate();
    }
}

void Window::handleHostTitleBarNcMouseDown(Point position) {
    const TitleBarPart part = titleBarPartAt(position);
    if (part == TitleBarPart::Minimize || part == TitleBarPart::Maximize ||
        part == TitleBarPart::Close) {
        titleBarPressed_ = part;
        titleBarHover_ = part;
        invalidate();
    }
}

void Window::handleHostTitleBarNcMouseUp(Point position) {
    if (titleBarPressed_ == TitleBarPart::None) {
        return;
    }
    const TitleBarPart pressed = titleBarPressed_;
    titleBarPressed_ = TitleBarPart::None;
    const TitleBarPart released = titleBarPartAt(position);
    titleBarHover_ = released;
    invalidate();
    if (released == pressed) {
        performTitleBarAction(pressed);
    }
}

void Window::handleHostMouseDown(Point position,
                                 MouseButton button,
                                 bool ctrl,
                                 bool shift,
                                 bool alt) {
    Tooltip::hide(*this);
    if (activePopup_ != nullptr && activePopup_->isOpen() &&
        activePopup_->closeOnOutsideClick() &&
        !activePopup_->bounds().contains(position)) {
        activePopup_->close();
        return;
    }

    if (captured_ != nullptr || titleBarPressed_ != TitleBarPart::None) {
        return;
    }

    // A pointer press outside the focused editor is an explicit commit. Tab
    // focus changes, window deactivation and programmatic focus changes do not
    // take this path.
    if (button == MouseButton::Left && activePopup_ == nullptr && focused_ != nullptr) {
        Widget* hit = hitTest(position);
        if (hit == nullptr || !containsWidget(focused_, hit)) {
            focused_->onPointerPressOutside();
        }
    }

    const TitleBarPart titlePart = titleBarPartAt(position);
    if (titlePart != TitleBarPart::None) {
        if (button == MouseButton::Left &&
            titlePart != TitleBarPart::Caption) {
            titleBarPressed_ = titlePart;
            titleBarHover_ = titlePart;
            if (host_) {
                host_->captureMouse(true);
            }
            invalidate();
        }
        return;
    }

    Widget* target = hitTest(position);
    if (target == nullptr) {
        return;
    }

    if (Widget* focus = focusCandidate(target)) {
        setFocusWidget(focus);
    }

    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        MouseEvent event = makeMouseEvent(widget, position, button, ctrl, shift, alt);
        if (widget->onMouseDown(event)) {
            captured_ = widget;
            if (host_) {
                host_->captureMouse(true);
            }
            break;
        }
    }
}

void Window::handleHostMouseUp(Point position,
                               MouseButton button,
                               bool ctrl,
                               bool shift,
                               bool alt) {
    if (titleBarPressed_ != TitleBarPart::None) {
        const TitleBarPart pressed = titleBarPressed_;
        titleBarPressed_ = TitleBarPart::None;
        const TitleBarPart released = titleBarPartAt(position);
        titleBarHover_ = released;
        if (host_) {
            host_->captureMouse(false);
        }
        invalidate();
        if (button == MouseButton::Left && released == pressed) {
            performTitleBarAction(pressed);
        }
        return;
    }

    if (captured_ != nullptr) {
        Widget* target = captured_;
        captured_ = nullptr;
        MouseEvent event = makeMouseEvent(target, position, button, ctrl, shift, alt);
        target->onMouseUp(event);
        if (host_) {
            host_->captureMouse(false);
        }
        handleHostMouseMove(position);
        return;
    }

    Widget* target = hitTest(position);
    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        MouseEvent event = makeMouseEvent(widget, position, button, ctrl, shift, alt);
        if (widget->onMouseUp(event)) {
            break;
        }
    }
}

void Window::handleHostMouseLeave() {
    Tooltip::hide(*this);
    if (titleBarPressed_ != TitleBarPart::None) {
        titleBarPressed_ = TitleBarPart::None;
        invalidate();
    }
    if (titleBarHover_ != TitleBarPart::None) {
        titleBarHover_ = TitleBarPart::None;
        invalidate();
    }
    if (captured_ != nullptr) {
        return;
    }
    if (hovered_ != nullptr) {
        hovered_->onMouseLeave();
        hovered_->invalidate();
        hovered_ = nullptr;
    }
}

void Window::handleHostWheel(Point position, float delta, bool ctrl, bool shift, bool alt) {
    Widget* target = hitTest(position);
    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        WheelEvent event = makeWheelEvent(widget, position, delta, ctrl, shift, alt);
        if (widget->onWheel(event)) {
            break;
        }
    }
}

void Window::handleHostKeyDown(Key key, bool repeat, bool ctrl, bool shift, bool alt) {
    if (activePopup_ != nullptr && activePopup_->isOpen() && key == Key::Escape) {
        activePopup_->close();
        return;
    }
    if (key == Key::Tab) {
        focusNext(shift);
        return;
    }

    Widget* target = focused_ != nullptr ? focused_ : this;
    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        KeyEvent event;
        event.key = key;
        event.repeat = repeat;
        event.ctrl = ctrl;
        event.shift = shift;
        event.alt = alt;
        if (widget->onKeyDown(event)) {
            break;
        }
    }
}

void Window::handleHostKeyUp(Key key, bool repeat, bool ctrl, bool shift, bool alt) {
    Widget* target = focused_ != nullptr ? focused_ : this;
    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        KeyEvent event;
        event.key = key;
        event.repeat = repeat;
        event.ctrl = ctrl;
        event.shift = shift;
        event.alt = alt;
        if (widget->onKeyUp(event)) {
            break;
        }
    }
}

void Window::handleHostTextInput(char32_t character) {
    Widget* target = focused_ != nullptr ? focused_ : this;
    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        if (widget->onTextInput(character)) {
            break;
        }
    }
}

void Window::handleHostImeComposition(std::string_view text) {
    if (focused_ != nullptr) {
        focused_->onImeComposition(text);
    }
}

void Window::handleHostImeEndComposition() {
    if (focused_ != nullptr) {
        focused_->onImeEndComposition();
    }
}

void Window::handleHostCaptureLost() {
    if (titleBarPressed_ != TitleBarPart::None) {
        titleBarPressed_ = TitleBarPart::None;
        invalidate();
    }
    if (captured_ == nullptr) {
        return;
    }
    Widget* widget = captured_;
    captured_ = nullptr;
    widget->onCaptureLost();
    widget->invalidate();
}

void Window::handleHostDestroyed() {
    focused_ = nullptr;
    hovered_ = nullptr;
    captured_ = nullptr;
    titleBarHover_ = TitleBarPart::None;
    titleBarPressed_ = TitleBarPart::None;
    closed.emit();
}

void Window::handleHostDpiChanged() {
    invalidate();
}

void Window::handleHostActivate(bool active) {
    if (active_ == active) {
        return;
    }
    active_ = active;
    if (!active) {
        titleBarHover_ = TitleBarPart::None;
        if (titleBarPressed_ != TitleBarPart::None) {
            titleBarPressed_ = TitleBarPart::None;
            if (host_) {
                host_->captureMouse(false);
            }
        }
    }
    invalidate();
}

Cursor Window::cursorAt(Point windowPosition) {
    if (titleBarPartAt(windowPosition) != TitleBarPart::None) {
        return Cursor::Arrow;
    }
    Widget* target = hitTest(windowPosition);
    for (Widget* widget = target; widget != nullptr; widget = widget->parent()) {
        const Point origin = widget->mapToWindow({0.0f, 0.0f});
        const Cursor cursor = widget->cursorForPosition(
            {windowPosition.x - origin.x, windowPosition.y - origin.y});
        if (cursor != Cursor::Default) {
            return cursor;
        }
    }
    return Cursor::Arrow;
}

void Window::notifyWidgetStateChanged(Widget* widget) {
    if (widget == nullptr) {
        return;
    }

    if (focused_ != nullptr && containsWidget(widget, focused_) && !isEffectivelyUsable(focused_)) {
        setFocusWidget(nullptr);
    }
    if (hovered_ != nullptr && containsWidget(widget, hovered_) && !isEffectivelyUsable(hovered_)) {
        hovered_->onMouseLeave();
        hovered_->invalidate();
        hovered_ = nullptr;
    }
    if (captured_ != nullptr && containsWidget(widget, captured_) && !isEffectivelyUsable(captured_)) {
        Widget* lost = captured_;
        captured_ = nullptr;
        lost->onCaptureLost();
        lost->invalidate();
        if (host_) {
            host_->captureMouse(false);
        }
    }
}

void Window::notifyWidgetRemoved(Widget* widget) {
    if (widget == nullptr) {
        return;
    }

    if (activePopup_ != nullptr && containsWidget(widget, activePopup_)) {
        activePopup_ = nullptr;
    }
    if (focused_ != nullptr && containsWidget(widget, focused_)) {
        setFocusWidget(nullptr);
    }
    if (hovered_ != nullptr && containsWidget(widget, hovered_)) {
        hovered_->onMouseLeave();
        hovered_ = nullptr;
    }
    if (captured_ != nullptr && containsWidget(widget, captured_)) {
        Widget* lost = captured_;
        captured_ = nullptr;
        lost->onCaptureLost();
        if (host_) {
            host_->captureMouse(false);
        }
    }
}

bool Window::isEffectivelyUsable(const Widget* widget) const {
    if (widget == nullptr || widget->window() != this) {
        return false;
    }
    for (const Widget* current = widget; current != nullptr; current = current->parent()) {
        if (!current->visible() || !current->enabled()) {
            return false;
        }
        if (current == this) {
            break;
        }
    }
    return true;
}

bool Window::containsWidget(const Widget* root, const Widget* widget) const {
    for (const Widget* current = widget; current != nullptr; current = current->parent()) {
        if (current == root) {
            return true;
        }
    }
    return false;
}

Widget* Window::focusCandidate(Widget* widget) const {
    for (Widget* current = widget; current != nullptr && current != this; current = current->parent()) {
        if (current->focusable() &&
            (current->focusPolicy() == FocusPolicy::ClickFocus ||
             current->focusPolicy() == FocusPolicy::StrongFocus)) {
            return current;
        }
    }
    return nullptr;
}

void Window::collectFocusable(Widget* widget, std::vector<Widget*>& out) const {
    if (widget == nullptr || !widget->visible() || !widget->enabled()) {
        return;
    }
    if (widget->focusable() &&
        (widget->focusPolicy() == FocusPolicy::TabFocus ||
         widget->focusPolicy() == FocusPolicy::StrongFocus)) {
        out.push_back(widget);
    }
    for (const auto& child : widget->children()) {
        collectFocusable(child.get(), out);
    }
}

MouseEvent Window::makeMouseEvent(Widget* target,
                                  Point windowPosition,
                                  MouseButton button,
                                  bool ctrl,
                                  bool shift,
                                  bool alt) const {
    MouseEvent event;
    event.windowPosition = windowPosition;
    event.position = target->mapFromWindow(windowPosition);
    event.button = button;
    event.ctrl = ctrl;
    event.shift = shift;
    event.alt = alt;
    return event;
}

WheelEvent Window::makeWheelEvent(Widget* target,
                                  Point windowPosition,
                                  float delta,
                                  bool ctrl,
                                  bool shift,
                                  bool alt) const {
    WheelEvent event;
    event.windowPosition = windowPosition;
    event.position = target->mapFromWindow(windowPosition);
    event.delta = delta;
    event.ctrl = ctrl;
    event.shift = shift;
    event.alt = alt;
    return event;
}

}  // namespace crui
