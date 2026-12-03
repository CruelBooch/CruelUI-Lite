#include "crui/widgets/text_input.h"

#include "crui/theme.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "crui/layout.h"
#include "crui/popup.h"
#include "crui/widgets/button.h"
#include "crui/widgets/panel.h"
#include "crui/window.h"

namespace crui {

namespace {

constexpr char32_t kReplacement = 0xFFFD;
constexpr char32_t kPasswordMask = 0x2022;

std::u32string decodeUtf8(std::string_view text) {
    std::u32string result;
    result.reserve(text.size());
    for (std::size_t index = 0; index < text.size();) {
        const unsigned char lead = static_cast<unsigned char>(text[index]);
        std::size_t length = 0;
        char32_t codepoint = kReplacement;

        if (lead < 0x80) {
            codepoint = lead;
            length = 1;
        } else if ((lead & 0xE0) == 0xC0) {
            codepoint = lead & 0x1Fu;
            length = 2;
        } else if ((lead & 0xF0) == 0xE0) {
            codepoint = lead & 0x0Fu;
            length = 3;
        } else if ((lead & 0xF8) == 0xF0) {
            codepoint = lead & 0x07u;
            length = 4;
        } else {
            result.push_back(kReplacement);
            ++index;
            continue;
        }

        if (index + length > text.size()) {
            result.push_back(kReplacement);
            break;
        }

        bool valid = true;
        for (std::size_t offset = 1; offset < length; ++offset) {
            const unsigned char continuation =
                static_cast<unsigned char>(text[index + offset]);
            if ((continuation & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            codepoint = (codepoint << 6) | (continuation & 0x3Fu);
        }

        if (!valid) {
            result.push_back(kReplacement);
            ++index;
            continue;
        }

        result.push_back(codepoint);
        index += length;
    }
    return result;
}

std::string encodeUtf8(std::u32string_view text) {
    std::string result;
    result.reserve(text.size());
    for (char32_t codepoint : text) {
        if (codepoint <= 0x7F) {
            result.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7FF) {
            result.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
            result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        } else if (codepoint <= 0xFFFF) {
            result.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
            result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
            result.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        }
    }
    return result;
}

bool isWordCodepoint(char32_t codepoint) {
    if (codepoint == U'_') {
        return true;
    }
    if (codepoint >= U'0' && codepoint <= U'9') {
        return true;
    }
    if (codepoint >= U'a' && codepoint <= U'z') {
        return true;
    }
    if (codepoint >= U'A' && codepoint <= U'Z') {
        return true;
    }
    return codepoint >= 0x80;
}

std::u32string normalizeText(std::string_view text, bool multiline) {
    std::u32string result = decodeUtf8(text);
    std::u32string normalized;
    normalized.reserve(result.size());
    for (char32_t codepoint : result) {
        if (codepoint == U'\r') {
            continue;
        }
        if (!multiline && (codepoint == U'\n' || codepoint == U'\t')) {
            normalized.push_back(U' ');
        } else {
            normalized.push_back(codepoint);
        }
    }
    return normalized;
}

}  // namespace

TextInput::TextInput(bool multiline) : multiline_(multiline) {
    // Use a CJK-first family so a Latin space after a Chinese glyph does not
    // switch DWrite's fallback metrics and shift the glyph baseline.
    style_.font.family = "Microsoft YaHei UI";
    style_.font.size = 14.0f;
    style_.font.weight = 400;
    focusAnimation_.snapTo(0.0f);
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::IBeam);
    setPreferredSize(multiline ? Size{320.0f, 120.0f} : Size{220.0f, 34.0f});
}

std::string TextInput::text() const {
    return encodeUtf8(std::u32string_view(text_.data(), text_.size()));
}

void TextInput::setText(std::string text, bool notify) {
    std::u32string normalized = normalizeText(text, multiline_);
    if (normalized == text_) {
        return;
    }
    text_ = std::move(normalized);
    composition_.clear();
    clearHistory();
    caret_ = text_.size();
    anchor_ = caret_;
    scrollX_ = 0.0f;
    scrollY_ = 0.0f;
    markLayoutDirty();
    if (hasFocus()) {
        ensureLayout();
        ensureCaretVisible();
    }
    invalidate();
    notifyImeIfFocused();
    if (notify) {
        notifyTextChanged();
    }
}

void TextInput::setPlaceholder(std::string placeholder) {
    placeholder_ = std::move(placeholder);
    invalidate();
}

void TextInput::setReadOnly(bool readOnly) {
    if (readOnly_ == readOnly) {
        return;
    }
    readOnly_ = readOnly;
    invalidate();
}

void TextInput::setPasswordMode(bool password) {
    if (password_ == password) {
        return;
    }
    password_ = password;
    markLayoutDirty();
    if (hasFocus()) {
        ensureLayout();
        ensureCaretVisible();
    }
    invalidate();
    notifyImeIfFocused();
}

void TextInput::setStyle(const TextInputStyle& style) {
    style_ = style;
    lineHeightPx_ = 0.0f;
    markLayoutDirty();
    if (hasFocus()) {
        ensureLayout();
        ensureCaretVisible();
    }
    invalidate();
    notifyImeIfFocused();
}

void TextInput::setWordWrap(bool enabled) {
    if (wordWrap_ == enabled) {
        return;
    }
    wordWrap_ = enabled;
    markLayoutDirty();
    ensureLayout();
    ensureCaretVisible();
    invalidate();
}

void TextInput::selectAll() {
    anchor_ = 0;
    caret_ = text_.size();
    if (hasFocus()) {
        ensureCaretVisible();
    }
    invalidate();
    notifyImeIfFocused();
}

void TextInput::select(std::size_t begin, std::size_t end) {
    begin = std::min(begin, text_.size());
    end = std::min(end, text_.size());
    anchor_ = std::min(begin, end);
    caret_ = std::max(begin, end);
    if (hasFocus()) {
        ensureCaretVisible();
    }
    invalidate();
    notifyImeIfFocused();
}

void TextInput::clear() {
    setText({}, true);
}

bool TextInput::copySelection() {
    if (password_ || !hasSelection() || window() == nullptr) {
        return false;
    }
    return window()->setClipboardText(selectedText());
}

bool TextInput::cutSelection() {
    if (password_ || !hasSelection() || window() == nullptr) {
        return false;
    }
    if (!window()->setClipboardText(selectedText())) {
        return false;
    }
    deleteSelection();
    markLayoutDirty();
    ensureCaretVisible();
    invalidate();
    notifyImeIfFocused();
    notifyTextChanged();
    return true;
}

bool TextInput::pasteClipboard() {
    if (window() == nullptr) {
        return false;
    }
    const std::string text = window()->clipboardText();
    if (text.empty()) {
        return false;
    }
    const std::u32string decoded = decodeUtf8(text);
    insertText(std::u32string_view(decoded.data(), decoded.size()));
    return true;
}

void TextInput::setContextMenuItems(std::vector<TextContextMenuItem> items) {
    contextMenuItems_ = std::move(items);
    customContextMenu_ = true;
}

void TextInput::resetContextMenuItems() {
    contextMenuItems_.clear();
    customContextMenu_ = false;
}

void TextInput::showContextMenu(Point localPosition) {
    Window* owner = window();
    if (owner == nullptr) {
        return;
    }

    std::vector<TextContextMenuItem> items;
    if (customContextMenu_) {
        items = contextMenuItems_;
    } else {
        const bool selection = hasSelection();
        items.push_back({"撤销", [](TextInput& input) { input.undo(); }, false,
                         canUndo()});
        items.push_back({"重做", [](TextInput& input) { input.redo(); }, false,
                         canRedo()});
        items.push_back({"", {}, true, false});
        items.push_back({"剪切", [](TextInput& input) { input.cutSelection(); }, false,
                         selection});
        items.push_back({"复制", [](TextInput& input) { input.copySelection(); }, false,
                         selection});
        items.push_back({"粘贴", [](TextInput& input) { input.pasteClipboard(); }, false,
                         owner->clipboardText().size() > 0});
        items.push_back({"", {}, true, false});
        items.push_back({"全选", [](TextInput& input) { input.selectAll(); }, false, true});
    }
    if (items.empty()) {
        return;
    }

    if (contextMenu_ == nullptr) {
        contextMenu_ = owner->addChild<Popup>();
        contextMenu_->setBackground(Color::hex(0x0D1626));
        contextMenu_->setBorder(Color::hex(0x34465F), 1.0f);
        contextMenu_->setCornerRadius(8.0f);
    }

    contextMenu_->clearChildren();
    auto* layout = contextMenu_->setLayout<StackLayout>(
        StackLayout::Direction::Vertical, 2.0f, Insets{4.0f});

    ButtonStyle itemStyle;
    itemStyle.background = Color::transparent();
    itemStyle.hoverBackground = Color::hex(0x17233A);
    itemStyle.pressedBackground = Color::hex(0x1D2B47);
    itemStyle.textColor = Color::hex(0xD6E2F5);
    itemStyle.cornerRadius = 6.0f;
    itemStyle.font.size = 12.0f;

    float height = 8.0f;
    for (TextContextMenuItem& item : items) {
        if (item.separator) {
            auto* line = contextMenu_->addChild<Panel>();
            line->setBackground(Color::hex(0x1E2B42));
            line->setPreferredSize({1.0f, 1.0f});
            layout->add(*line);
            height += 3.0f;
            continue;
        }

        auto* button = contextMenu_->addChild<Button>(item.label);
        button->setStyle(itemStyle);
        button->setEnabled(item.enabled);
        button->setPreferredSize({172.0f, 30.0f});
        layout->add(*button);
        height += 32.0f;
        if (item.action) {
            auto action = item.action;
            button->clicked.connect([this, action = std::move(action)] {
                if (contextMenu_ != nullptr) {
                    contextMenu_->close();
                }
                if (action) {
                    action(*this);
                }
            });
        }
    }

    const Point point = mapToWindow(localPosition);
    const float width = 188.0f;
    float y = point.y;
    if (y + height > owner->height()) {
        y = std::max(0.0f, point.y - height);
    }
    contextMenu_->open({std::max(0.0f, std::min(point.x, owner->width() - width)),
                        y,
                        width,
                        height});
    owner->setFocusWidget(this);
}

std::size_t TextInput::selectionBegin() const {
    return std::min(caret_, anchor_);
}

std::size_t TextInput::selectionEnd() const {
    return std::max(caret_, anchor_);
}

void TextInput::setCaretIndex(std::size_t index, bool extend) {
    ensureLayout();
    setCaretInternal(index, extend);
}

void TextInput::markLayoutDirty() {
    layoutDirty_ = true;
    layoutWidth_ = -1.0f;
    advances_.clear();
}

float TextInput::contentWidth() const {
    return std::max(1.0f, width() - style_.padding.horizontal());
}

float TextInput::contentHeight() const {
    return std::max(1.0f, height() - style_.padding.vertical());
}

float TextInput::visibleContentWidth() const {
    const float bars = verticalScrollbar_ ? style_.scrollbarThickness + 2.0f : 0.0f;
    return std::max(1.0f, contentWidth() - bars);
}

float TextInput::visibleContentHeight() const {
    const float bars = horizontalScrollbar_ ? style_.scrollbarThickness + 2.0f : 0.0f;
    return std::max(1.0f, contentHeight() - bars);
}

float TextInput::maxScrollX() const {
    if (lines_.empty()) {
        return 0.0f;
    }
    float widest = 0.0f;
    for (const VisualLine& line : lines_) {
        widest = std::max(widest, line.width);
    }
    return std::max(0.0f, widest - visibleContentWidth());
}

float TextInput::maxScrollY() const {
    const float total = static_cast<float>(lines_.size()) * lineHeightPx();
    return std::max(0.0f, total - visibleContentHeight());
}

void TextInput::updateScrollbarState() {
    verticalScrollbar_ = false;
    horizontalScrollbar_ = false;
    if (!multiline_) {
        return;
    }
    const float totalHeight = static_cast<float>(lines_.size()) * lineHeightPx();
    verticalScrollbar_ = totalHeight > contentHeight() + 0.5f;
    if (!wordWrap_) {
        float widest = 0.0f;
        for (const VisualLine& line : lines_) {
            widest = std::max(widest, line.width);
        }
        horizontalScrollbar_ = widest > contentWidth() + 0.5f;
    }
    scrollX_ = std::clamp(scrollX_, 0.0f, maxScrollX());
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScrollY());
}

Rect TextInput::verticalScrollbarTrack() const {
    const float thickness = style_.scrollbarThickness;
    const float top = style_.padding.top;
    const float height = std::max(0.0f, contentHeight() -
                                           (horizontalScrollbar_ ? thickness + 2.0f : 0.0f));
    return {width() - style_.padding.right - thickness, top, thickness, height};
}

Rect TextInput::horizontalScrollbarTrack() const {
    const float thickness = style_.scrollbarThickness;
    const float left = style_.padding.left;
    const float width = std::max(0.0f, contentWidth() -
                                          (verticalScrollbar_ ? thickness + 2.0f : 0.0f));
    return {left, height() - style_.padding.bottom - thickness, width, thickness};
}

Rect TextInput::verticalScrollbarThumb() const {
    const Rect track = verticalScrollbarTrack();
    const float minimum = std::min(style_.scrollbarMinThumb, track.height);
    const float total = std::max(1.0f, static_cast<float>(lines_.size()) * lineHeightPx());
    const float thumbHeight =
        std::clamp(track.height * (visibleContentHeight() / total), minimum, track.height);
    const float max = maxScrollY();
    const float t = max > 0.0f ? std::clamp(scrollY_ / max, 0.0f, 1.0f) : 0.0f;
    return {track.x, track.y + t * (track.height - thumbHeight), track.width, thumbHeight};
}

Rect TextInput::horizontalScrollbarThumb() const {
    const Rect track = horizontalScrollbarTrack();
    const float minimum = std::min(style_.scrollbarMinThumb, track.width);
    float widest = 0.0f;
    for (const VisualLine& line : lines_) {
        widest = std::max(widest, line.width);
    }
    const float thumbWidth =
        std::clamp(track.width * (visibleContentWidth() / std::max(1.0f, widest)),
                   minimum, track.width);
    const float max = maxScrollX();
    const float t = max > 0.0f ? std::clamp(scrollX_ / max, 0.0f, 1.0f) : 0.0f;
    return {track.x + t * (track.width - thumbWidth), track.y, thumbWidth, track.height};
}

float TextInput::lineHeightPx() const {
    if (style_.lineHeight > 0.0f) {
        return style_.lineHeight;
    }
    return lineHeightPx_ > 0.0f ? lineHeightPx_ : style_.font.size * 1.4f;
}

float TextInput::measureRaw(std::u32string_view text) {
    if (text.empty()) {
        return 0.0f;
    }
    std::u32string masked;
    if (password_) {
        masked.assign(text.size(), kPasswordMask);
        text = masked;
    }
    if (window() != nullptr) {
        const Size measured =
            window()->measureText(encodeUtf8(text), style_.font);
        if (measured.width > 0.0f) {
            return measured.width;
        }
    }
    return static_cast<float>(text.size()) * style_.font.size * 0.6f;
}

void TextInput::rebuildAdvances() {
    advances_.assign(text_.size() + 1, 0.0f);
    for (std::size_t index = 0; index < text_.size(); ++index) {
        const float advance =
            measureRaw(std::u32string_view(text_.data() + index, 1));
        advances_[index + 1] = advances_[index] + advance;
    }
}

float TextInput::measureRange(std::size_t begin, std::size_t end) {
    if (begin >= end || text_.empty()) {
        return 0.0f;
    }
    begin = std::min(begin, text_.size());
    end = std::min(end, text_.size());
    if (advances_.size() != text_.size() + 1) {
        rebuildAdvances();
    }
    return advances_[end] - advances_[begin];
}

void TextInput::ensureLayout() {
    if (!layoutDirty_ && layoutWidth_ == contentWidth()) {
        return;
    }
    rebuildLayout();
}

void TextInput::rebuildLayout() {
    lines_.clear();

    if (style_.lineHeight > 0.0f) {
        lineHeightPx_ = style_.lineHeight;
    } else if (window() != nullptr) {
        const Size measured = window()->measureText("Ag", style_.font);
        lineHeightPx_ = measured.height > 0.0f ? measured.height : style_.font.size * 1.4f;
    } else {
        lineHeightPx_ = style_.font.size * 1.4f;
    }

    rebuildAdvances();
    const float available = contentWidth();
    if (!multiline_) {
        lines_.push_back(VisualLine{0, text_.size(), measureRange(0, text_.size())});
    } else {
        std::size_t lineBegin = 0;
        for (std::size_t index = 0; index < text_.size();) {
            if (text_[index] == U'\n') {
                lines_.push_back(
                    VisualLine{lineBegin, index, measureRange(lineBegin, index)});
                ++index;
                lineBegin = index;
                continue;
            }

            const std::size_t next = index + 1;
            if (wordWrap_ && index > lineBegin && measureRange(lineBegin, next) > available) {
                std::size_t breakAt = index;
                for (std::size_t pos = index; pos > lineBegin; --pos) {
                    if (text_[pos - 1] == U' ') {
                        breakAt = pos;
                        break;
                    }
                }
                if (breakAt == lineBegin || breakAt == index) {
                    breakAt = index;
                }
                lines_.push_back(
                    VisualLine{lineBegin, breakAt, measureRange(lineBegin, breakAt)});
                lineBegin = breakAt;
                index = lineBegin;
                continue;
            }
            index = next;
        }
        lines_.push_back(
            VisualLine{lineBegin, text_.size(), measureRange(lineBegin, text_.size())});
    }

    caret_ = std::min(caret_, text_.size());
    anchor_ = std::min(anchor_, text_.size());
    layoutDirty_ = false;
    layoutWidth_ = available;
    updateScrollbarState();
}

float TextInput::lineTop(std::size_t line) const {
    if (!multiline_) {
        return (height() - lineHeightPx()) * 0.5f;
    }
    return style_.padding.top + static_cast<float>(line) * lineHeightPx() - scrollY_;
}

std::size_t TextInput::lineForCaret(std::size_t caret) const {
    if (lines_.empty()) {
        return 0;
    }
    const std::size_t clamped = std::min(caret, text_.size());
    for (std::size_t index = 0; index < lines_.size(); ++index) {
        const VisualLine& line = lines_[index];
        if (clamped < line.end) {
            return index;
        }
        if (clamped == line.end) {
            if (index + 1 < lines_.size() && lines_[index + 1].begin == line.end) {
                continue;
            }
            return index;
        }
    }
    return lines_.size() - 1;
}

std::size_t TextInput::caretAtLineX(std::size_t lineIndex, float x) {
    if (lines_.empty()) {
        return 0;
    }
    const VisualLine& line = lines_[std::min(lineIndex, lines_.size() - 1)];
    if (x <= 0.0f) {
        return line.begin;
    }

    for (std::size_t index = line.begin; index < line.end; ++index) {
        const float before = measureRange(line.begin, index);
        const float after = measureRange(line.begin, index + 1);
        if (x < (before + after) * 0.5f) {
            return index;
        }
    }
    return line.end;
}

std::size_t TextInput::caretFromPoint(Point point) {
    ensureLayout();
    if (lines_.empty()) {
        return 0;
    }

    if (!multiline_) {
        const float x = point.x - style_.padding.left + scrollX_;
        return caretAtLineX(0, x);
    }

    const float contentY = point.y - style_.padding.top + scrollY_;
    int line = static_cast<int>(std::floor(contentY / lineHeightPx()));
    line = std::clamp(line, 0, static_cast<int>(lines_.size()) - 1);
    return caretAtLineX(static_cast<std::size_t>(line),
                        point.x - style_.padding.left + scrollX_);
}

void TextInput::ensureCaretVisible() {
    ensureLayout();
    if (lines_.empty()) {
        return;
    }

    const std::size_t line = lineForCaret(caret_);
    if (!multiline_) {
        const float caretX = measureRange(0, caret_);
        const float available = visibleContentWidth();
        const float max = maxScrollX();
        scrollX_ = std::clamp(scrollX_, 0.0f, max);
        if (caretX < scrollX_) {
            scrollX_ = caretX;
        } else if (caretX > scrollX_ + available) {
            scrollX_ = caretX - available;
        }
        scrollX_ = std::clamp(scrollX_, 0.0f, max);
        return;
    }

    const float top = static_cast<float>(line) * lineHeightPx();
    const float bottom = top + lineHeightPx();
    const float available = visibleContentHeight();
    const float maxScroll = maxScrollY();
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScroll);
    if (top < scrollY_) {
        scrollY_ = top;
    } else if (bottom > scrollY_ + available) {
        scrollY_ = bottom - available;
    }
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScroll);
    // Keep wrapped multiline scrolling line-aligned so the top row is never
    // half cut. No-wrap horizontal text still uses line alignment vertically.
    scrollY_ = std::floor(scrollY_ / lineHeightPx()) * lineHeightPx();
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScroll);

    const float caretX = measureRange(lines_[line].begin, caret_);
    const float horizontalAvailable = visibleContentWidth();
    const float maxX = maxScrollX();
    scrollX_ = std::clamp(scrollX_, 0.0f, maxX);
    if (caretX < scrollX_) {
        scrollX_ = caretX;
    } else if (caretX > scrollX_ + horizontalAvailable) {
        scrollX_ = caretX - horizontalAvailable;
    }
    scrollX_ = std::clamp(scrollX_, 0.0f, maxX);
}

void TextInput::setCaretInternal(std::size_t index, bool extend) {
    caret_ = std::min(index, text_.size());
    if (!extend) {
        anchor_ = caret_;
    }
    ensureCaretVisible();
    invalidate();
    notifyImeIfFocused();
}

void TextInput::moveHorizontal(int direction, bool word, bool extend) {
    if (!extend && hasSelection()) {
        setCaretInternal(direction < 0 ? selectionBegin() : selectionEnd(), false);
        return;
    }

    std::size_t target = caret_;
    if (word) {
        target = direction < 0 ? previousWordBoundary(caret_) : nextWordBoundary(caret_);
    } else if (direction < 0) {
        target = caret_ > 0 ? caret_ - 1 : 0;
    } else {
        target = std::min(text_.size(), caret_ + 1);
    }
    setCaretInternal(target, extend);
}

void TextInput::moveVertical(int direction, bool extend) {
    if (!multiline_) {
        return;
    }
    ensureLayout();
    const std::size_t line = lineForCaret(caret_);
    const float desiredX = measureRange(lines_[line].begin, caret_);
    int target = static_cast<int>(line) + direction;
    target = std::clamp(target, 0, static_cast<int>(lines_.size()) - 1);

    if (target == static_cast<int>(line)) {
        setCaretInternal(direction < 0 ? lines_[line].begin : lines_[line].end, extend);
        return;
    }
    setCaretInternal(caretAtLineX(static_cast<std::size_t>(target), desiredX), extend);
}

void TextInput::moveHomeEnd(bool end, bool document, bool extend) {
    if (document) {
        setCaretInternal(end ? text_.size() : 0, extend);
        return;
    }
    ensureLayout();
    const std::size_t line = lineForCaret(caret_);
    setCaretInternal(end ? lines_[line].end : lines_[line].begin, extend);
}

std::size_t TextInput::previousWordBoundary(std::size_t from) const {
    if (from == 0) {
        return 0;
    }
    std::size_t index = std::min(from, text_.size());
    while (index > 0 && !isWordCodepoint(text_[index - 1])) {
        --index;
    }
    while (index > 0 && isWordCodepoint(text_[index - 1])) {
        --index;
    }
    return index;
}

std::size_t TextInput::nextWordBoundary(std::size_t from) const {
    std::size_t index = std::min(from, text_.size());
    while (index < text_.size() && isWordCodepoint(text_[index])) {
        ++index;
    }
    while (index < text_.size() && !isWordCodepoint(text_[index])) {
        ++index;
    }
    return index;
}

void TextInput::insertText(std::u32string_view input) {
    if (readOnly_ || input.empty()) {
        return;
    }

    std::u32string filtered;
    filtered.reserve(input.size());
    for (char32_t codepoint : input) {
        if (!multiline_ && (codepoint == U'\n' || codepoint == U'\r')) {
            filtered.push_back(U' ');
        } else if (codepoint == U'\r') {
            continue;
        } else {
            filtered.push_back(codepoint);
        }
    }
    if (filtered.empty()) {
        return;
    }

    ensureLayout();
    pushUndo(filtered.size() == 1);
    const std::size_t begin = selectionBegin();
    const std::size_t end = selectionEnd();
    text_.erase(begin, end - begin);
    text_.insert(begin, filtered);
    caret_ = begin + filtered.size();
    anchor_ = caret_;
    if (lastEditKind_ == EditKind::Insert) {
        lastCaret_ = caret_;
    }
    markLayoutDirty();
    ensureCaretVisible();
    invalidate();
    notifyImeIfFocused();
    notifyTextChanged();
}

void TextInput::deleteSelection() {
    if (!hasSelection()) {
        return;
    }
    ensureLayout();
    pushUndo(false);
    const std::size_t begin = selectionBegin();
    const std::size_t end = selectionEnd();
    text_.erase(begin, end - begin);
    caret_ = begin;
    anchor_ = begin;
    markLayoutDirty();
    ensureCaretVisible();
    invalidate();
    notifyImeIfFocused();
    notifyTextChanged();
}

bool TextInput::deleteBackward(bool word) {
    if (readOnly_) {
        return true;
    }
    if (hasSelection()) {
        deleteSelection();
        return true;
    }
    if (caret_ == 0) {
        return true;
    }

    ensureLayout();
    pushUndo(false);
    const std::size_t begin = word ? previousWordBoundary(caret_) : caret_ - 1;
    text_.erase(begin, caret_ - begin);
    caret_ = begin;
    anchor_ = begin;
    markLayoutDirty();
    ensureCaretVisible();
    invalidate();
    notifyImeIfFocused();
    notifyTextChanged();
    return true;
}

bool TextInput::deleteForward(bool word) {
    if (readOnly_) {
        return true;
    }
    if (hasSelection()) {
        deleteSelection();
        return true;
    }
    if (caret_ >= text_.size()) {
        return true;
    }

    ensureLayout();
    pushUndo(false);
    const std::size_t end = word ? nextWordBoundary(caret_) : caret_ + 1;
    text_.erase(caret_, end - caret_);
    markLayoutDirty();
    ensureCaretVisible();
    invalidate();
    notifyImeIfFocused();
    notifyTextChanged();
    return true;
}

std::string TextInput::selectedText() const {
    if (!hasSelection()) {
        return {};
    }
    const std::u32string fragment =
        text_.substr(selectionBegin(), selectionEnd() - selectionBegin());
    return encodeUtf8(std::u32string_view(fragment.data(), fragment.size()));
}

void TextInput::pushUndo(bool coalesce) {
    if (readOnly_) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (coalesce && lastEditKind_ == EditKind::Insert && !hasSelection() &&
        caret_ == lastCaret_ &&
        now - lastEditTime_ < std::chrono::milliseconds(800)) {
        lastEditTime_ = now;
        return;
    }

    undoStack_.push_back(HistoryState{text_, caret_, anchor_});
    if (undoStack_.size() > 100) {
        undoStack_.erase(undoStack_.begin());
    }
    redoStack_.clear();
    lastEditKind_ = coalesce ? EditKind::Insert : EditKind::None;
    lastCaret_ = caret_;
    lastEditTime_ = now;
}

void TextInput::restoreHistory(HistoryState state) {
    text_ = std::move(state.text);
    caret_ = std::min(state.caret, text_.size());
    anchor_ = std::min(state.anchor, text_.size());
    composition_.clear();
    scrollX_ = 0.0f;
    scrollY_ = 0.0f;
    markLayoutDirty();
    if (hasFocus()) {
        ensureLayout();
        ensureCaretVisible();
    }
    invalidate();
    notifyImeIfFocused();
    notifyTextChanged();
}

bool TextInput::undo() {
    if (readOnly_ || undoStack_.empty()) {
        return false;
    }
    redoStack_.push_back(HistoryState{text_, caret_, anchor_});
    HistoryState state = std::move(undoStack_.back());
    undoStack_.pop_back();
    lastEditKind_ = EditKind::None;
    restoreHistory(std::move(state));
    return true;
}

bool TextInput::redo() {
    if (readOnly_ || redoStack_.empty()) {
        return false;
    }
    undoStack_.push_back(HistoryState{text_, caret_, anchor_});
    HistoryState state = std::move(redoStack_.back());
    redoStack_.pop_back();
    lastEditKind_ = EditKind::None;
    restoreHistory(std::move(state));
    return true;
}

void TextInput::clearHistory() {
    undoStack_.clear();
    redoStack_.clear();
    lastEditKind_ = EditKind::None;
}

void TextInput::notifyTextChanged() {
    if (!textChanged.empty()) {
        textChanged.emit(text());
    }
}

void TextInput::onPaint(Painter& painter) {
    ensureLayout();

    const bool active = enabled();
    const float radius = std::max(
        0.0f, std::min(Theme::controlRadius(style_.cornerRadius, width(), height()),
                       std::min(width(), height()) * 0.5f));
    const Color background =
        active ? style_.background : style_.background.withAlpha(style_.background.a * 0.5f);
    const Color textColor = active ? style_.text : style_.text.withAlpha(0.4f);
    const Color placeholderColor =
        active ? style_.placeholder : style_.placeholder.withAlpha(0.3f);
    const float focusT = focusAnimation_.value();
    const Color baseBorder = style_.border.withAlpha(0.85f);
    const Color border{
        baseBorder.r + (style_.focusBorder.r - baseBorder.r) * focusT,
        baseBorder.g + (style_.focusBorder.g - baseBorder.g) * focusT,
        baseBorder.b + (style_.focusBorder.b - baseBorder.b) * focusT,
        baseBorder.a + (style_.focusBorder.a - baseBorder.a) * focusT};
    painter.fillRoundRect(Rect{0.0f, 0.0f, width(), height()}, radius, background);
    if (style_.showFrame) {
        const float frameWidth = Theme::borderWidth(1.0f);
        const float inset = frameWidth * 0.5f;
        painter.strokeRoundRect(Rect{inset, inset, std::max(0.0f, width() - frameWidth),
                                     std::max(0.0f, height() - frameWidth)},
                                std::max(0.0f, radius - inset),
                                border,
                                frameWidth + focusT * 0.5f);
    }

    painter.save();
    const Rect content{style_.padding.left,
                       style_.padding.top,
                       visibleContentWidth(),
                       visibleContentHeight()};
    if (!painter.clipRect(content)) {
        painter.restore();
        return;
    }

    const float horizontalScroll = scrollX_;
    const std::size_t selBegin = selectionBegin();
    const std::size_t selEnd = selectionEnd();

    if (selBegin != selEnd) {
        for (std::size_t index = 0; index < lines_.size(); ++index) {
            const VisualLine& line = lines_[index];
            if (selEnd <= line.begin || selBegin >= line.end) {
                continue;
            }
            std::size_t from = std::max(selBegin, line.begin);
            std::size_t to = std::min(selEnd, line.end);
            float x1 = style_.padding.left + measureRange(line.begin, from) - horizontalScroll;
            float x2 = style_.padding.left + measureRange(line.begin, to) - horizontalScroll;
            if (selBegin <= line.begin) {
                x1 = style_.padding.left;
            }
            if (selEnd >= line.end) {
                x2 = style_.padding.left + contentWidth();
            }
            if (x2 > x1) {
                // Extended single-line bands overlap on adjacent wrapped rows;
                // multiline selection uses the exact row height instead.
                const float extra =
                    multiline_ ? 0.0f : std::max(0.0f, style_.selectionExtraHeight);
                const float y = lineTop(index) - extra * 0.5f;
                painter.fillRect(Rect{x1, y, x2 - x1, lineHeightPx() + extra},
                                 style_.selection);
            }
        }
    }

    TextStyle textStyle;
    textStyle.font = style_.font;
    textStyle.color = textColor;
    textStyle.align = TextAlign::Left;
    textStyle.valign = TextVAlign::Top;

    for (std::size_t index = 0; index < lines_.size(); ++index) {
        const float top = lineTop(index);
        if (top + lineHeightPx() < content.top() || top > content.bottom()) {
            continue;
        }
        const VisualLine& line = lines_[index];
        std::u32string fragment = text_.substr(line.begin, line.end - line.begin);
        if (password_) {
            fragment.assign(fragment.size(), kPasswordMask);
        }
        const std::string utf8 =
            encodeUtf8(std::u32string_view(fragment.data(), fragment.size()));
        painter.drawText(utf8,
                         Rect{style_.padding.left - horizontalScroll,
                              top,
                              contentWidth() + horizontalScroll,
                              lineHeightPx()},
                         textStyle);
    }

    if (text_.empty() && composition_.empty() && !placeholder_.empty()) {
        TextStyle placeholderStyle = textStyle;
        placeholderStyle.color = placeholderColor;
        painter.drawText(placeholder_,
                         Rect{style_.padding.left,
                              lineTop(0),
                              contentWidth(),
                              lineHeightPx()},
                         placeholderStyle);
    }

    const std::size_t caretLineIndex = lineForCaret(caret_);
    const float caretBaseX =
        style_.padding.left + measureRange(lines_[caretLineIndex].begin, caret_) -
        horizontalScroll;
    const float caretTop = lineTop(caretLineIndex);
    float compositionWidth = 0.0f;
    if (!composition_.empty()) {
        compositionWidth = measureRaw(composition_);
        TextStyle compositionStyle = textStyle;
        compositionStyle.color = style_.caret;
        painter.drawText(encodeUtf8(composition_),
                         Rect{caretBaseX,
                              caretTop,
                              std::max(1.0f, compositionWidth + 2.0f),
                              lineHeightPx()},
                         compositionStyle);
        painter.drawLine({caretBaseX, caretTop + lineHeightPx() - 1.0f},
                         {caretBaseX + compositionWidth,
                          caretTop + lineHeightPx() - 1.0f},
                         style_.caret,
                         1.0f);
    }

    if (hasFocus() && active) {
        const float x = caretBaseX + compositionWidth;
        painter.drawLine({x, caretTop + 1.0f},
                         {x, caretTop + lineHeightPx() - 1.0f},
                         style_.caret,
                         1.5f);
    }

    painter.restore();
    paintScrollbars(painter);
}

void TextInput::paintScrollbars(Painter& painter) {
    const float radius = style_.scrollbarThickness * 0.5f;
    if (verticalScrollbar_) {
        const Rect track = verticalScrollbarTrack();
        if (style_.scrollbarTrack.visible()) {
            painter.fillRoundRect(track, radius, style_.scrollbarTrack);
        }
        if (style_.scrollbarThumb.visible()) {
            const Color thumb = scrollbarHover_ == ScrollbarDrag::Vertical
                                    ? style_.scrollbarThumbHover
                                    : style_.scrollbarThumb;
            painter.fillRoundRect(verticalScrollbarThumb(), radius, thumb);
        }
    }
    if (horizontalScrollbar_) {
        const Rect track = horizontalScrollbarTrack();
        if (style_.scrollbarTrack.visible()) {
            painter.fillRoundRect(track, radius, style_.scrollbarTrack);
        }
        if (style_.scrollbarThumb.visible()) {
            const Color thumb = scrollbarHover_ == ScrollbarDrag::Horizontal
                                    ? style_.scrollbarThumbHover
                                    : style_.scrollbarThumb;
            painter.fillRoundRect(horizontalScrollbarThumb(), radius, thumb);
        }
    }
}

bool TextInput::hitVerticalScrollbar(Point point) const {
    if (!verticalScrollbar_) {
        return false;
    }
    const Rect track = verticalScrollbarTrack();
    return point.x >= track.x - 8.0f && point.x <= track.right() + 8.0f &&
           point.y >= track.y - 4.0f && point.y <= track.bottom() + 4.0f;
}

bool TextInput::hitHorizontalScrollbar(Point point) const {
    if (!horizontalScrollbar_) {
        return false;
    }
    const Rect track = horizontalScrollbarTrack();
    return point.y >= track.y - 8.0f && point.y <= track.bottom() + 8.0f &&
           point.x >= track.x - 4.0f && point.x <= track.right() + 4.0f;
}

bool TextInput::updateScrollbarDrag(Point point) {
    if (scrollbarDrag_ == ScrollbarDrag::Vertical) {
        const Rect track = verticalScrollbarTrack();
        const Rect thumb = verticalScrollbarThumb();
        const float span = track.height - thumb.height;
        if (span <= 0.0f) {
            return true;
        }
        const float t = std::clamp((point.y - track.y - thumb.height * 0.5f) / span,
                                   0.0f, 1.0f);
        scrollY_ = t * maxScrollY();
    } else if (scrollbarDrag_ == ScrollbarDrag::Horizontal) {
        const Rect track = horizontalScrollbarTrack();
        const Rect thumb = horizontalScrollbarThumb();
        const float span = track.width - thumb.width;
        if (span <= 0.0f) {
            return true;
        }
        const float t = std::clamp((point.x - track.x - thumb.width * 0.5f) / span,
                                   0.0f, 1.0f);
        scrollX_ = t * maxScrollX();
    } else {
        return false;
    }
    invalidate();
    notifyImeIfFocused();
    return true;
}

bool TextInput::updateScrollbarHover(Point point) {
    ScrollbarDrag hover = ScrollbarDrag::None;
    if (scrollbarDrag_ != ScrollbarDrag::None) {
        hover = scrollbarDrag_;
    } else if (hitVerticalScrollbar(point)) {
        hover = ScrollbarDrag::Vertical;
    } else if (hitHorizontalScrollbar(point)) {
        hover = ScrollbarDrag::Horizontal;
    }
    if (scrollbarHover_ == hover) {
        return hover != ScrollbarDrag::None;
    }
    scrollbarHover_ = hover;
    invalidate();
    return hover != ScrollbarDrag::None;
}

bool TextInput::onMouseDown(MouseEvent& event) {
    if (!enabled()) {
        return false;
    }
    if (event.button == MouseButton::Right) {
        setFocus();
        ensureLayout();
        const std::size_t index = caretFromPoint(event.position);
        // Keep an existing selection when the context menu is opened inside
        // it, so Copy/Cut still act on the selected text. Right-clicking
        // outside the selection moves the caret and clears it as usual.
        if (!hasSelection() || index < selectionBegin() || index > selectionEnd()) {
            setCaretInternal(index, false);
        }
        showContextMenu(event.position);
        return true;
    }
    if (event.button != MouseButton::Left) {
        return false;
    }
    setFocus();
    ensureLayout();
    if (hitVerticalScrollbar(event.position)) {
        scrollbarDrag_ = ScrollbarDrag::Vertical;
        scrollbarHover_ = ScrollbarDrag::Vertical;
        updateScrollbarDrag(event.position);
        return true;
    }
    if (hitHorizontalScrollbar(event.position)) {
        scrollbarDrag_ = ScrollbarDrag::Horizontal;
        scrollbarHover_ = ScrollbarDrag::Horizontal;
        updateScrollbarDrag(event.position);
        return true;
    }
    const std::size_t index = caretFromPoint(event.position);
    setCaretInternal(index, event.shift);
    dragging_ = true;
    return true;
}

bool TextInput::onMouseMove(MouseEvent& event) {
    if (scrollbarDrag_ != ScrollbarDrag::None) {
        return updateScrollbarDrag(event.position);
    }
    if (!dragging_) {
        updateScrollbarHover(event.position);
        return false;
    }
    const std::size_t index = caretFromPoint(event.position);
    setCaretInternal(index, true);
    return true;
}

bool TextInput::onMouseUp(MouseEvent& event) {
    if (event.button != MouseButton::Left) {
        return false;
    }
    if (scrollbarDrag_ != ScrollbarDrag::None) {
        scrollbarDrag_ = ScrollbarDrag::None;
        updateScrollbarHover(event.position);
        return true;
    }
    if (!dragging_) {
        return false;
    }
    dragging_ = false;
    return true;
}

bool TextInput::onWheel(WheelEvent& event) {
    if (!multiline_ || !enabled()) {
        return false;
    }
    ensureLayout();
    if (event.shift && horizontalScrollbar_) {
        scrollX_ = std::clamp(scrollX_ - event.delta * style_.font.size * 3.0f,
                              0.0f, maxScrollX());
    } else {
        scrollY_ = std::clamp(scrollY_ - event.delta * lineHeightPx() * 3.0f,
                              0.0f, maxScrollY());
    }
    invalidate();
    notifyImeIfFocused();
    return true;
}

bool TextInput::onKeyDown(KeyEvent& event) {
    if (!enabled()) {
        return false;
    }

    const bool ctrl = event.ctrl;
    const bool shift = event.shift;

    if (ctrl) {
        switch (event.key) {
            case Key::A:
                selectAll();
                return true;
            case Key::C: {
                if (hasSelection() && window() != nullptr) {
                    window()->setClipboardText(selectedText());
                }
                return true;
            }
            case Key::X: {
                if (hasSelection() && window() != nullptr) {
                    window()->setClipboardText(selectedText());
                    if (!readOnly_) {
                        deleteSelection();
                    }
                }
                return true;
            }
            case Key::V: {
                if (readOnly_ || window() == nullptr) {
                    return true;
                }
                const std::string paste = window()->clipboardText();
                if (!paste.empty()) {
                    const std::u32string decoded = decodeUtf8(paste);
                    insertText(std::u32string_view(decoded.data(), decoded.size()));
                }
                return true;
            }
            case Key::Z:
                if (shift) {
                    redo();
                } else {
                    undo();
                }
                return true;
            case Key::Y:
                redo();
                return true;
            case Key::Left:
                moveHorizontal(-1, true, shift);
                return true;
            case Key::Right:
                moveHorizontal(1, true, shift);
                return true;
            case Key::Home:
                moveHomeEnd(false, true, shift);
                return true;
            case Key::End:
                moveHomeEnd(true, true, shift);
                return true;
            case Key::Backspace:
                return deleteBackward(true);
            case Key::Delete:
                return deleteForward(true);
            default:
                break;
        }
    }

    switch (event.key) {
        case Key::Left:
            moveHorizontal(-1, false, shift);
            return true;
        case Key::Right:
            moveHorizontal(1, false, shift);
            return true;
        case Key::Up:
            if (multiline_) {
                moveVertical(-1, shift);
                return true;
            }
            return false;
        case Key::Down:
            if (multiline_) {
                moveVertical(1, shift);
                return true;
            }
            return false;
        case Key::Home:
            moveHomeEnd(false, false, shift);
            return true;
        case Key::End:
            moveHomeEnd(true, false, shift);
            return true;
        case Key::Backspace:
            return deleteBackward(false);
        case Key::Delete:
            return deleteForward(false);
        case Key::Enter:
            if (readOnly_) {
                return true;
            }
            if (multiline_) {
                if (submitOnEnter_ && !event.shift) {
                    onSubmit();
                } else {
                    insertText(U"\n");
                }
            } else {
                onSubmit();
            }
            return true;
        default:
            return false;
    }
}

bool TextInput::onTextInput(char32_t character) {
    if (!enabled() || readOnly_) {
        return false;
    }
    if (character < 0x20 || character == 0x7F) {
        return false;
    }
    if (!multiline_ && (character == U'\n' || character == U'\r')) {
        return false;
    }
    insertText(std::u32string_view(&character, 1));
    return true;
}

void TextInput::onImeComposition(std::string_view text) {
    std::u32string composition = decodeUtf8(text);
    if (composition == composition_) {
        return;
    }
    composition_ = std::move(composition);
    invalidate();
    notifyImeIfFocused();
}

void TextInput::onImeEndComposition() {
    if (composition_.empty()) {
        return;
    }
    composition_.clear();
    invalidate();
    notifyImeIfFocused();
}

void TextInput::onFocusIn() {
    ensureLayout();
    ensureCaretVisible();
    focusAnimation_.start(1.0f, 0.14f, Easing::EaseOutCubic);
    if (focusAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
    notifyImePositionChanged();
}

void TextInput::onFocusOut() {
    dragging_ = false;
    composition_.clear();
    focusAnimation_.start(0.0f, 0.12f, Easing::EaseOutCubic);
    if (focusAnimation_.running()) {
        requestAnimation();
    }
    invalidate();
}

bool TextInput::onAnimationFrame(float deltaSeconds) {
    if (!focusAnimation_.running()) {
        return false;
    }
    focusAnimation_.tick(deltaSeconds);
    return focusAnimation_.running();
}

void TextInput::onResize(Size size) {
    (void)size;
    markLayoutDirty();
    if (hasFocus()) {
        ensureLayout();
        ensureCaretVisible();
        notifyImePositionChanged();
    }
}

void TextInput::onCaptureLost() {
    dragging_ = false;
    scrollbarDrag_ = ScrollbarDrag::None;
    invalidate();
}

void TextInput::onMouseLeave() {
    if (scrollbarHover_ != ScrollbarDrag::None) {
        scrollbarHover_ = ScrollbarDrag::None;
        invalidate();
    }
}

Cursor TextInput::cursorForPosition(Point localPosition) const {
    if (hitVerticalScrollbar(localPosition) || hitHorizontalScrollbar(localPosition)) {
        return Cursor::Arrow;
    }
    return cursor();
}

Rect TextInput::imeCaretRect() {
    ensureLayout();
    if (lines_.empty()) {
        return {};
    }

    const std::size_t line = lineForCaret(caret_);
    const float localX = style_.padding.left +
                         measureRange(lines_[line].begin, caret_) - scrollX_;
    const float localY = lineTop(line);
    const Point windowPoint = mapToWindow(Point{localX, localY});
    return Rect{windowPoint.x, windowPoint.y, 1.0f, lineHeightPx()};
}

void TextInput::notifyImeIfFocused() {
    if (hasFocus()) {
        notifyImePositionChanged();
    }
}

PasswordBox::PasswordBox() : TextInput(false) {
    setPasswordMode(true);
    setPreferredSize({220.0f, 34.0f});
}

TextBox::TextBox(std::string text) : TextInput(false) {
    setText(std::move(text), false);
}

void TextBox::onSubmit() {
    lastSubmittedText_ = text();
    submitted.emit();
}

void TextBox::onPointerPressOutside() {
    const std::string current = text();
    if (current == lastSubmittedText_) {
        return;
    }
    lastSubmittedText_ = current;
    submitted.emit();
}

TextEdit::TextEdit(std::string text) : TextInput(true) {
    setText(std::move(text), false);
    setPreferredSize({320.0f, 120.0f});
}

void TextEdit::onSubmit() {
    submitted.emit();
}

}  // namespace crui
