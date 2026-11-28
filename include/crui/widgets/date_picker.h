#pragma once

#include <string>

#include "crui/painter.h"
#include "crui/signal.h"
#include "crui/widget.h"

namespace crui {

class Popup;
class Button;
class Label;

struct CalendarDate {
    int year = 2000;
    int month = 1;
    int day = 1;
};

inline bool operator==(const CalendarDate& a, const CalendarDate& b) {
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

struct DatePickerStyle {
    Color background = Color::hex(0x0A111E);
    Color border = Color::hex(0x34465F);
    Color focusBorder = Color::hex(0x5B8CFF);
    Color text = Color::hex(0xE7EEFB);
    Color arrow = Color::hex(0xB9D0FF);
    Font font;
    float cornerRadius = 9.0f;
};

class DatePicker final : public Widget {
public:
    explicit DatePicker(CalendarDate date = {});

    Signal<CalendarDate> dateChanged;

    CalendarDate date() const { return date_; }
    void setDate(CalendarDate date, bool notify = true);

    void setMinimumYear(int year) { minimumYear_ = year; }
    void setMaximumYear(int year) { maximumYear_ = year; }

    void setStyle(const DatePickerStyle& style);
    const DatePickerStyle& style() const { return style_; }

    void onPaint(Painter& painter) override;
    bool onMouseDown(MouseEvent& event) override;
    bool onKeyDown(KeyEvent& event) override;
    void onFocusIn() override;
    void onFocusOut() override;

private:
    bool ensurePopup();
    void buildCalendar();
    void updateCalendar();
    void openPopup();
    void shiftMonth(int delta);

    DatePickerStyle style_;
    CalendarDate date_;
    int minimumYear_ = 1900;
    int maximumYear_ = 2100;
    int displayYear_ = 2000;
    int displayMonth_ = 1;
    Popup* popup_ = nullptr;
    Label* monthLabel_ = nullptr;
    Button* dayButtons_[42] = {};
    int dayNumbers_[42] = {};
};

}  // namespace crui
