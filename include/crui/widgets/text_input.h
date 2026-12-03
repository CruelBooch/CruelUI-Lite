#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "crui/animation.h"
#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

class Popup;
class TextInput;

struct TextContextMenuItem {
    std::string label;
    std::function<void(TextInput&)> action;
    bool separator = false;
    bool enabled = true;
};

struct TextInputStyle {
    Font font;
    Color background = Color::hex(0xFFFFFF);
    Color border = Color::hex(0xCBD5E1);
    Color focusBorder = Color::hex(0x2563EB);
    Color text = Color::hex(0x0F172A);
    Color placeholder = Color::hex(0x94A3B8);
    Color selection = Color::hex(0xBFDBFE);
    Color caret = Color::hex(0x2563EB);
    Insets padding{10.0f, 6.0f, 10.0f, 6.0f};
    float cornerRadius = 8.0f;
    float lineHeight = 0.0f;  // 0 = derive from the font
    float selectionExtraHeight = 2.0f;  // extra vertical padding for single-line selection
    bool showFrame = true;
    Color scrollbarTrack = Color::hex(0x000000, 0.14f);
    Color scrollbarThumb = Color::hex(0x8A9AB7, 0.55f);
    Color scrollbarThumbHover = Color::hex(0x8A9AB7, 0.78f);
    float scrollbarThickness = 8.0f;
    float scrollbarMinThumb = 28.0f;
};

// Shared implementation for TextBox and TextEdit. Indices exposed by the API
// are Unicode code-point indices, not UTF-8 byte offsets.
class TextInput : public Widget {
public:
    Signal<std::string> textChanged;

    std::string text() const;
    void setText(std::string text, bool notify = true);

    const std::string& placeholder() const { return placeholder_; }
    void setPlaceholder(std::string placeholder);

    bool readOnly() const { return readOnly_; }
    void setReadOnly(bool readOnly);

    bool passwordMode() const { return password_; }
    void setPasswordMode(bool password);

    bool multiline() const { return multiline_; }

    // TextEdit default inserts a newline on Enter. When enabled, plain Enter
    // submits through TextEdit::submitted and Shift+Enter inserts a newline.
    void setSubmitOnEnter(bool enabled) { submitOnEnter_ = enabled; }
    bool submitOnEnter() const { return submitOnEnter_; }

    // Multiline only. Disabling soft wrap keeps logical lines intact and
    // enables the horizontal scrollbar.
    void setWordWrap(bool enabled);
    bool wordWrap() const { return wordWrap_; }

    void setStyle(const TextInputStyle& style);
    const TextInputStyle& style() const { return style_; }

    void selectAll();
    void select(std::size_t begin, std::size_t end);
    void clear();

    bool copySelection();
    bool cutSelection();
    bool pasteClipboard();

    // Edit history. Programmatic setText() clears both stacks.
    bool canUndo() const { return !readOnly_ && !undoStack_.empty(); }
    bool canRedo() const { return !readOnly_ && !redoStack_.empty(); }
    bool undo();
    bool redo();

    // Replaces the built-in Cut/Copy/Paste/Select All menu.
    void setContextMenuItems(std::vector<TextContextMenuItem> items);
    void resetContextMenuItems();

    std::size_t caretIndex() const { return caret_; }
    float scrollX() const { return scrollX_; }
    float scrollY() const { return scrollY_; }
    std::size_t selectionBegin() const;
    std::size_t selectionEnd() const;
    bool hasSelection() const { return caret_ != anchor_; }
    void setCaretIndex(std::size_t index, bool extend = false);

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onMouseMove(MouseEvent& event) override;
    bool onMouseUp(MouseEvent& event) override;
    bool onWheel(WheelEvent& event) override;
    bool onKeyDown(KeyEvent& event) override;
    bool onTextInput(char32_t character) override;
    void onImeComposition(std::string_view text) override;
    void onImeEndComposition() override;
    crui::Rect imeCaretRect() override;
    void onFocusIn() override;
    void onFocusOut() override;
    bool onAnimationFrame(float deltaSeconds) override;
    void onResize(Size size) override;
    void onCaptureLost() override;
    void onMouseLeave() override;
    Cursor cursorForPosition(Point localPosition) const override;

protected:
    explicit TextInput(bool multiline);
    virtual void onSubmit() {}

private:
    struct VisualLine {
        std::size_t begin = 0;
        std::size_t end = 0;
        float width = 0.0f;
    };

    void markLayoutDirty();
    void ensureLayout();
    void rebuildAdvances();
    void rebuildLayout();
    void ensureCaretVisible();
    float measureRaw(std::u32string_view text);
    float measureRange(std::size_t begin, std::size_t end);
    float contentWidth() const;
    float contentHeight() const;
    float visibleContentWidth() const;
    float visibleContentHeight() const;
    float maxScrollX() const;
    float maxScrollY() const;
    void updateScrollbarState();
    Rect verticalScrollbarTrack() const;
    Rect horizontalScrollbarTrack() const;
    Rect verticalScrollbarThumb() const;
    Rect horizontalScrollbarThumb() const;
    void paintScrollbars(Painter& painter);
    bool hitVerticalScrollbar(Point point) const;
    bool hitHorizontalScrollbar(Point point) const;
    bool updateScrollbarDrag(Point point);
    bool updateScrollbarHover(Point point);
    float lineHeightPx() const;
    float lineTop(std::size_t line) const;
    std::size_t lineForCaret(std::size_t caret) const;
    std::size_t caretAtLineX(std::size_t line, float x);
    std::size_t caretFromPoint(Point point);
    void setCaretInternal(std::size_t index, bool extend);
    void moveHorizontal(int direction, bool word, bool extend);
    void moveVertical(int direction, bool extend);
    void moveHomeEnd(bool end, bool document, bool extend);
    void insertText(std::u32string_view input);
    void deleteSelection();
    bool deleteBackward(bool word);
    bool deleteForward(bool word);
    std::size_t previousWordBoundary(std::size_t from) const;
    std::size_t nextWordBoundary(std::size_t from) const;
    std::string selectedText() const;
    void notifyTextChanged();
    void notifyImeIfFocused();
    void showContextMenu(Point localPosition);

    struct HistoryState {
        std::u32string text;
        std::size_t caret = 0;
        std::size_t anchor = 0;
    };
    enum class EditKind { None, Insert };
    void pushUndo(bool coalesce);
    void restoreHistory(HistoryState state);
    void clearHistory();

    std::vector<HistoryState> undoStack_;
    std::vector<HistoryState> redoStack_;
    EditKind lastEditKind_ = EditKind::None;
    std::size_t lastCaret_ = 0;
    std::chrono::steady_clock::time_point lastEditTime_{};

    std::u32string text_;
    std::u32string composition_;
    std::string placeholder_;
    TextInputStyle style_;
    std::vector<TextContextMenuItem> contextMenuItems_;
    Popup* contextMenu_ = nullptr;
    bool customContextMenu_ = false;
    Animation focusAnimation_;
    std::vector<VisualLine> lines_;
    std::vector<float> advances_;
    std::size_t caret_ = 0;
    std::size_t anchor_ = 0;
    float scrollX_ = 0.0f;
    float scrollY_ = 0.0f;
    float lineHeightPx_ = 0.0f;
    float layoutWidth_ = -1.0f;
    bool multiline_ = false;
    bool readOnly_ = false;
    bool password_ = false;
    bool dragging_ = false;
    bool layoutDirty_ = true;
    bool submitOnEnter_ = false;
    bool wordWrap_ = true;
    bool verticalScrollbar_ = false;
    bool horizontalScrollbar_ = false;
    enum class ScrollbarDrag { None, Vertical, Horizontal };
    ScrollbarDrag scrollbarDrag_ = ScrollbarDrag::None;
    ScrollbarDrag scrollbarHover_ = ScrollbarDrag::None;
};

class TextBox final : public TextInput {
public:
    explicit TextBox(std::string text = {});
    Signal<> submitted;
    void onPointerPressOutside() override;

private:
    void onSubmit() override;

    std::string lastSubmittedText_;
};

class TextEdit final : public TextInput {
public:
    explicit TextEdit(std::string text = {});
    Signal<> submitted;

private:
    void onSubmit() override;
};

class PasswordBox final : public TextInput {
public:
    PasswordBox();
};

}  // namespace crui
