#include "crui/widgets/chat_composer.h"

#include <algorithm>
#include <utility>

#include "crui/layout.h"
#include "crui/theme.h"
#include "crui/widgets/label.h"

namespace crui {
namespace {

Color blend(Color from, Color to, float amount) {
    return {from.r + (to.r - from.r) * amount,
            from.g + (to.g - from.g) * amount,
            from.b + (to.b - from.b) * amount,
            from.a + (to.a - from.a) * amount};
}

std::string trim(std::string value) {
    const auto isSpace = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (!value.empty() && isSpace(static_cast<unsigned char>(value.front()))) {
        value.erase(value.begin());
    }
    while (!value.empty() && isSpace(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return value;
}

}  // namespace

ChatComposer::ChatComposer() {
    setBackground(Theme::colors().surface);
    setBorder(Theme::colors().border, 1.0f);
    setCornerRadius(22.0f);
    setPreferredSize({720.0f, 140.0f});

    auto* layout = setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 10.0f, Insets{16.0f, 14.0f, 16.0f, 14.0f});

    auto* composer = addChild<TextEdit>(std::string{});
    composer->setSubmitOnEnter(true);
    editor_ = composer;
    TextInputStyle editorStyle;
    editorStyle.background = Color::transparent();
    editorStyle.border = Color::transparent();
    editorStyle.focusBorder = Color::transparent();
    editorStyle.text = Theme::colors().text;
    editorStyle.placeholder = Theme::colors().textMuted;
    editorStyle.selection = Theme::colors().accent.withAlpha(0.30f);
    editorStyle.caret = Theme::colors().accent;
    editorStyle.font.size = 13.5f;
    editorStyle.padding = {4.0f, 3.0f, 8.0f, 3.0f};
    editorStyle.cornerRadius = 0.0f;
    editorStyle.lineHeight = 20.0f;
    editorStyle.showFrame = false;
    editorStyle.scrollbarTrack = Theme::colors().surface.withAlpha(0.35f);
    editorStyle.scrollbarThumb = Theme::colors().border.withAlpha(0.75f);
    editor_->setStyle(editorStyle);
    editor_->setPlaceholder("有什么可以帮你的？");
    editor_->setPreferredSize({1.0f, 58.0f});
    layout->add(*editor_, 1.0f);
    composer->submitted.connect([this] { submit(); });

    auto* bottom = addChild<Panel>();
    bottom->setBackground(Color::transparent());
    bottom->setPreferredSize({1.0f, 38.0f});
    layout->add(*bottom);
    auto* bottomLayout = bottom->setLayout<StackLayout>(
        StackLayout::Direction::Horizontal, 10.0f, Insets{});

    ButtonStyle attachStyle;
    attachStyle.background = Color::transparent();
    attachStyle.hoverBackground = Theme::colors().hover;
    attachStyle.pressedBackground = Theme::colors().surfaceAlt;
    attachStyle.textColor = Theme::colors().textMuted;
    attachStyle.cornerRadius = 16.0f;
    attachStyle.font.family = "Segoe MDL2 Assets";
    attachStyle.font.size = 14.0f;
    attach_ = bottom->addChild<Button>(u8"\uE710");
    attach_->setStyle(attachStyle);
    attach_->setPreferredSize({32.0f, 32.0f});
    bottomLayout->add(*attach_);
    attach_->clicked.connect([this] { attachClicked.emit(); });

    ComboBoxStyle quiet;
    quiet.background = Color::transparent();
    quiet.hoverBackground = Theme::colors().hover.withAlpha(0.55f);
    quiet.border = Color::transparent();
    quiet.focusBorder = Color::transparent();
    quiet.text = Theme::colors().textMuted;
    quiet.placeholder = Theme::colors().textMuted;
    quiet.arrow = Theme::colors().textMuted;
    quiet.itemHover = Theme::colors().hover;
    quiet.itemSelected = Theme::colors().selected;
    quiet.cornerRadius = 8.0f;
    quiet.font.size = 11.0f;

    auto* permissionIcon = bottom->addChild<Label>(u8"\uE72E", 11.0f, 400);
    TextStyle permissionIconStyle;
    permissionIconStyle.font.family = "Segoe MDL2 Assets";
    permissionIconStyle.font.size = 11.0f;
    permissionIconStyle.color = Theme::colors().textMuted;
    permissionIconStyle.align = TextAlign::Center;
    permissionIconStyle.valign = TextVAlign::Middle;
    permissionIcon->setTextStyle(permissionIconStyle);
    permissionIcon->setPreferredSize({16.0f, 34.0f});
    bottomLayout->add(*permissionIcon);

    permission_ = bottom->addChild<ComboBox>();
    permission_->setStyle(quiet);
    permission_->setItems({"完全权限", "只读", "受限"});
    permission_->setCurrentIndex(0, false);
    permission_->setPreferredSize({104.0f, 34.0f});
    bottomLayout->add(*permission_);

    auto* spacer = bottom->addChild<Widget>();
    spacer->setPreferredSize({1.0f, 1.0f});
    spacer->setDragTransparent(true);
    bottomLayout->add(*spacer, 1.0f);

    model_ = bottom->addChild<ComboBox>();
    model_->setStyle(quiet);
    model_->setItems({"DeepSeek-V4.1-Flash High", "DeepSeek-V4.1-Flash",
                      "DeepSeek-V4.1"});
    model_->setCurrentIndex(0, false);
    model_->setPreferredSize({240.0f, 34.0f});
    bottomLayout->add(*model_);

    ButtonStyle sendStyle;
    sendStyle.background = Theme::colors().accent;
    sendStyle.hoverBackground = blend(Theme::colors().accent, Color::white(), 0.12f);
    sendStyle.pressedBackground = blend(Theme::colors().accent, Color::black(), 0.12f);
    sendStyle.textColor = Color::white();
    sendStyle.cornerRadius = 18.0f;
    sendStyle.font.family = "Segoe MDL2 Assets";
    sendStyle.font.size = 14.0f;
    send_ = bottom->addChild<Button>(u8"\uE74A");
    send_->setStyle(sendStyle);
    send_->setPreferredSize({36.0f, 36.0f});
    bottomLayout->add(*send_);
    send_->clicked.connect([this] { submit(); });
}

void ChatComposer::setPlaceholder(std::string text) {
    editor_->setPlaceholder(std::move(text));
}

void ChatComposer::setPermissions(std::vector<std::string> items, int current) {
    permission_->setItems(std::move(items));
    if (permission_->items().empty()) {
        permission_->setCurrentIndex(-1, false);
        return;
    }
    permission_->setCurrentIndex(
        std::clamp(current, 0, static_cast<int>(permission_->items().size()) - 1),
        false);
}

void ChatComposer::setModels(std::vector<std::string> items, int current) {
    model_->setItems(std::move(items));
    if (model_->items().empty()) {
        model_->setCurrentIndex(-1, false);
        return;
    }
    model_->setCurrentIndex(
        std::clamp(current, 0, static_cast<int>(model_->items().size()) - 1), false);
}

std::string ChatComposer::text() const {
    return editor_->text();
}

void ChatComposer::clear() {
    editor_->setText({}, false);
}

void ChatComposer::submit() {
    const std::string value = trim(editor_->text());
    if (value.empty()) {
        return;
    }
    submitted.emit(value);
    clear();
}

}  // namespace crui
