#include "crui/widgets/combo_box.h"

#include "crui/theme.h"

#include <algorithm>
#include <utility>

#include "crui/layout.h"
#include "crui/popup.h"
#include "crui/widgets/button.h"
#include "crui/window.h"

namespace crui {

ComboBox::ComboBox() {
    style_.font.size = 13.0f;
    setPreferredSize({220.0f, 36.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
}

ComboBox::~ComboBox() {
    if (popup_ != nullptr && popup_->isOpen()) {
        popup_->close();
    }
}

void ComboBox::addItem(std::string text) {
    items_.push_back(std::move(text));
    if (current_ < 0 && !items_.empty()) {
        current_ = 0;
    }
    if (popup_ != nullptr && popup_->isOpen()) {
        rebuildPopup();
    }
    invalidate();
}

void ComboBox::setItems(std::vector<std::string> items) {
    items_ = std::move(items);
    current_ = items_.empty() ? -1 : std::clamp(current_, 0, static_cast<int>(items_.size()) - 1);
    if (!items_.empty() && current_ < 0) {
        current_ = 0;
    }
    if (popup_ != nullptr && popup_->isOpen()) {
        rebuildPopup();
    }
    invalidate();
}

void ComboBox::clearItems() {
    items_.clear();
    current_ = -1;
    closePopup();
    invalidate();
}

void ComboBox::setCurrentIndex(int index, bool notify) {
    if (items_.empty()) {
        index = -1;
    } else {
        index = std::clamp(index, 0, static_cast<int>(items_.size()) - 1);
    }
    if (current_ == index) {
        return;
    }
    current_ = index;
    if (popup_ != nullptr && popup_->isOpen()) {
        rebuildPopup();
    }
    invalidate();
    if (notify) {
        selectionChanged.emit(current_);
    }
}

std::string ComboBox::currentText() const {
    if (current_ >= 0 && current_ < static_cast<int>(items_.size())) {
        return items_[static_cast<std::size_t>(current_)];
    }
    return {};
}

void ComboBox::setPlaceholder(std::string text) {
    placeholder_ = std::move(text);
    invalidate();
}

void ComboBox::setStyle(const ComboBoxStyle& style) {
    style_ = style;
    invalidate();
}

void ComboBox::onPaint(Painter& painter) {
    const bool active = enabled();
    const float alpha = active ? 1.0f : 0.45f;
    const Color background = (hovered_ || (popup_ != nullptr && popup_->isOpen()))
                                 ? style_.hoverBackground
                                 : style_.background;
    const float radius = Theme::controlRadius(style_.cornerRadius, width(), height());
    painter.fillRoundRect({0.0f, 0.0f, width(), height()},
                          radius,
                          background.withAlpha(background.a * alpha));

    const Color border = hasFocus() ? style_.focusBorder : style_.border;
    const float frameWidth = Theme::borderWidth(hasFocus() ? 1.5f : 1.0f);
    painter.strokeRoundRect({frameWidth * 0.5f, frameWidth * 0.5f,
                             std::max(0.0f, width() - frameWidth),
                             std::max(0.0f, height() - frameWidth)},
                            radius,
                            border.withAlpha(border.a * alpha),
                            frameWidth);

    TextStyle text;
    text.font = style_.font;
    text.color = (current_ >= 0 ? style_.text : style_.placeholder)
                     .withAlpha(alpha);
    text.align = TextAlign::Left;
    text.valign = TextVAlign::Middle;
    painter.drawText(current_ >= 0 ? currentText() : placeholder_,
                     {12.0f, 0.0f, std::max(0.0f, width() - 46.0f), height()},
                     text);

    const float cx = width() - 18.0f;
    const float cy = height() * 0.5f;
    const Color arrow = style_.arrow.withAlpha(alpha);
    painter.drawLine({cx - 4.5f, cy - 2.0f}, {cx, cy + 2.5f}, arrow, 1.4f);
    painter.drawLine({cx, cy + 2.5f}, {cx + 4.5f, cy - 2.0f}, arrow, 1.4f);

    if (active && hasFocus() && showFocusRing()) {
        painter.strokeRoundRect({3.0f, 3.0f, width() - 6.0f, height() - 6.0f},
                                std::max(0.0f, style_.cornerRadius - 2.0f),
                                style_.focusBorder.withAlpha(0.55f),
                                1.0f);
    }
}

bool ComboBox::ensurePopup() {
    if (popup_ != nullptr) {
        return true;
    }
    Window* owner = window();
    if (owner == nullptr) {
        return false;
    }

    popup_ = owner->addChild<Popup>();
    popup_->setBackground(Color::hex(0x0D1626));
    popup_->setBorder(Color::hex(0x34465F), 1.0f);
    popup_->setCornerRadius(9.0f);
    rebuildPopup();
    return popup_ != nullptr;
}

void ComboBox::rebuildPopup() {
    if (popup_ == nullptr) {
        return;
    }

    popup_->clearChildren();
    auto* layout = popup_->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 2.0f, Insets{4.0f});

    ButtonStyle itemStyle;
    itemStyle.background = Color::transparent();
    itemStyle.hoverBackground = style_.itemHover;
    itemStyle.pressedBackground = style_.itemSelected;
    itemStyle.textColor = style_.text;
    itemStyle.cornerRadius = 6.0f;
    itemStyle.font = style_.font;

    for (int index = 0; index < static_cast<int>(items_.size()); ++index) {
        auto* item = popup_->addChild<Button>(items_[static_cast<std::size_t>(index)]);
        itemStyle.background = index == current_ ? style_.itemSelected
                                                 : Color::transparent();
        item->setStyle(itemStyle);
        item->setPreferredSize({std::max(1.0f, width() - 8.0f), 32.0f});
        layout->add(*item);
        item->clicked.connect([this, index] {
            setCurrentIndex(index);
            closePopup();
            if (window() != nullptr) {
                window()->setFocusWidget(this);
            }
        });
    }
}

void ComboBox::openPopup() {
    if (items_.empty() || !ensurePopup()) {
        return;
    }

    rebuildPopup();
    const float itemHeight = 34.0f;
    const float popupHeight =
        static_cast<float>(items_.size()) * itemHeight + 8.0f;
    Point origin = mapToWindow({0.0f, height()});
    Window* owner = window();
    if (owner != nullptr && origin.y + popupHeight > owner->height()) {
        origin.y = mapToWindow({0.0f, -popupHeight}).y;
    }
    if (owner != nullptr) {
        origin.y = std::clamp(origin.y, 0.0f, std::max(0.0f, owner->height() - popupHeight));
    }

    popup_->open({origin.x, origin.y, width(), popupHeight});
    if (owner != nullptr) {
        owner->setFocusWidget(this);
    }
}

void ComboBox::closePopup() {
    if (popup_ != nullptr && popup_->isOpen()) {
        popup_->close();
    }
}

bool ComboBox::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    pressed_ = true;
    invalidate();
    return true;
}

bool ComboBox::onMouseUp(MouseEvent& event) {
    if (event.button != MouseButton::Left || !pressed_) {
        return false;
    }
    pressed_ = false;
    const bool inside = Rect{0.0f, 0.0f, width(), height()}.contains(event.position);
    if (inside) {
        if (popup_ != nullptr && popup_->isOpen()) {
            closePopup();
        } else {
            openPopup();
        }
    }
    invalidate();
    return true;
}

void ComboBox::onMouseEnter() {
    if (!hovered_) {
        hovered_ = true;
        invalidate();
    }
}

void ComboBox::onMouseLeave() {
    if (hovered_ || pressed_) {
        hovered_ = false;
        pressed_ = false;
        invalidate();
    }
}

bool ComboBox::onKeyDown(KeyEvent& event) {
    if (!enabled() || event.repeat) {
        return false;
    }

    const bool open = popup_ != nullptr && popup_->isOpen();
    if (event.key == Key::Space || event.key == Key::Enter) {
        if (open) {
            closePopup();
        } else {
            openPopup();
        }
        return true;
    }
    if (event.key == Key::Escape) {
        if (open) {
            closePopup();
            return true;
        }
        return false;
    }
    if (event.key == Key::Up || event.key == Key::Down) {
        if (items_.empty()) {
            return false;
        }
        const int delta = event.key == Key::Up ? -1 : 1;
        setCurrentIndex(current_ < 0 ? 0 : current_ + delta);
        return true;
    }
    if (event.key == Key::Home) {
        setCurrentIndex(0);
        return true;
    }
    if (event.key == Key::End) {
        setCurrentIndex(static_cast<int>(items_.size()) - 1);
        return true;
    }
    return false;
}

void ComboBox::onCaptureLost() {
    pressed_ = false;
    invalidate();
}

void ComboBox::onFocusIn() {
    invalidate();
}

void ComboBox::onFocusOut() {
    invalidate();
}

}  // namespace crui
