#include "crui/widgets/date_picker.h"

#include "crui/theme.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>

#include "crui/popup.h"
#include "crui/widgets/button.h"
#include "crui/widgets/label.h"
#include "crui/window.h"

namespace crui {
namespace {

CalendarDate todayDate() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    return {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
}

int daysInMonth(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2) {
        const bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
        return leap ? 29 : 28;
    }
    if (month < 1 || month > 12) {
        return 31;
    }
    return days[month - 1];
}

// 0 = Sunday, 1 = Monday, ...
int weekdayOf(int year, int month, int day) {
    static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 3) {
        --year;
    }
    return (year + year / 4 - year / 100 + year / 400 +
            offsets[month - 1] + day) % 7;
}

ButtonStyle dayStyle(bool selected, bool today) {
    ButtonStyle style;
    style.background = selected ? Color::hex(0x2563EB) : Color::transparent();
    style.hoverBackground = selected ? Color::hex(0x1D4ED8) : Color::hex(0x17233A);
    style.pressedBackground = Color::hex(0x1E40AF);
    style.textColor = selected ? Color::white() : Color::hex(0xD6E2F5);
    style.cornerRadius = 6.0f;
    style.font.size = 11.0f;
    style.font.weight = selected ? 600 : 400;
    if (today && !selected) {
        style.borderColor = Color::hex(0x5B8CFF);
        style.borderWidth = 1.0f;
    }
    return style;
}

ButtonStyle navStyle() {
    ButtonStyle style;
    style.background = Color::transparent();
    style.hoverBackground = Color::hex(0x17233A);
    style.pressedBackground = Color::hex(0x1D2B47);
    style.textColor = Color::hex(0xB9D0FF);
    style.cornerRadius = 6.0f;
    style.font.size = 16.0f;
    return style;
}

constexpr float kCalendarWidth = 252.0f;
constexpr float kCalendarHeight = 324.0f;
constexpr float kCellStep = 32.0f;
constexpr float kRowStep = 30.0f;

}  // namespace

DatePicker::DatePicker(CalendarDate date) : date_(date) {
    if (date_.year < 1900 || date_.year > 2100) {
        date_ = todayDate();
    }
    style_.font.size = 12.0f;
    setPreferredSize({220.0f, 36.0f});
    setFocusPolicy(FocusPolicy::StrongFocus);
    setCursor(Cursor::Hand);
    displayYear_ = date_.year;
    displayMonth_ = date_.month;
    setDate(date_);
}

void DatePicker::setDate(CalendarDate date, bool notify) {
    date.year = std::clamp(date.year, minimumYear_, maximumYear_);
    date.month = std::clamp(date.month, 1, 12);
    date.day = std::clamp(date.day, 1, daysInMonth(date.year, date.month));
    if (date == date_) {
        return;
    }
    date_ = date;
    displayYear_ = date.year;
    displayMonth_ = date.month;
    if (popup_ != nullptr && popup_->isOpen()) {
        updateCalendar();
    }
    invalidate();
    if (notify) {
        dateChanged.emit(date_);
    }
}

void DatePicker::setStyle(const DatePickerStyle& style) {
    style_ = style;
    invalidate();
}

bool DatePicker::ensurePopup() {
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
    buildCalendar();
    return true;
}

void DatePicker::buildCalendar() {
    if (popup_ == nullptr) {
        return;
    }
    popup_->clearChildren();

    auto* prev = popup_->addChild<Button>("<");
    prev->setBounds(10.0f, 8.0f, 28.0f, 28.0f);
    prev->setStyle(navStyle());
    prev->clicked.connect([this] { shiftMonth(-1); });

    auto* next = popup_->addChild<Button>(">");
    next->setBounds(214.0f, 8.0f, 28.0f, 28.0f);
    next->setStyle(navStyle());
    next->clicked.connect([this] { shiftMonth(1); });

    monthLabel_ = popup_->addChild<Label>("", 12.5f, 600);
    monthLabel_->setColor(Color::hex(0xE7EEFB));
    monthLabel_->setAlign(TextAlign::Center);
    monthLabel_->setBounds(40.0f, 8.0f, 172.0f, 28.0f);

    const char* weekdays[] = {"一", "二", "三", "四", "五", "六", "日"};
    for (int i = 0; i < 7; ++i) {
        auto* label = popup_->addChild<Label>(weekdays[i], 10.0f, 500);
        label->setColor(Color::hex(0x5D6D89));
        label->setAlign(TextAlign::Center);
        label->setBounds(12.0f + static_cast<float>(i) * kCellStep,
                         42.0f,
                         30.0f,
                         18.0f);
    }

    for (int index = 0; index < 42; ++index) {
        auto* button = popup_->addChild<Button>("");
        const int column = index % 7;
        const int row = index / 7;
        button->setBounds(12.0f + static_cast<float>(column) * kCellStep,
                          68.0f + static_cast<float>(row) * kRowStep,
                          30.0f,
                          28.0f);
        button->setStyle(dayStyle(false, false));
        button->clicked.connect([this, index] {
            const int day = dayNumbers_[index];
            if (day <= 0) {
                return;
            }
            setDate({displayYear_, displayMonth_, day});
            if (popup_ != nullptr) {
                popup_->close();
            }
            setFocus();
        });
        dayButtons_[index] = button;
    }

    auto* today = popup_->addChild<Button>("今天");
    today->setBounds(12.0f, 284.0f, 76.0f, 28.0f);
    today->setStyle(dayStyle(false, false));
    today->clicked.connect([this] {
        setDate(todayDate());
        if (popup_ != nullptr) {
            popup_->close();
        }
        setFocus();
    });

    auto* hint = popup_->addChild<Label>("选择日期", 10.0f, 400);
    hint->setColor(Color::hex(0x5D6D89));
    hint->setAlign(TextAlign::Right);
    hint->setBounds(140.0f, 284.0f, 100.0f, 28.0f);

    updateCalendar();
}

void DatePicker::updateCalendar() {
    if (popup_ == nullptr || monthLabel_ == nullptr) {
        return;
    }

    char header[32];
    std::snprintf(header, sizeof(header), "%04d年%02d月", displayYear_, displayMonth_);
    monthLabel_->setText(header);

    const int firstWeekday = (weekdayOf(displayYear_, displayMonth_, 1) + 6) % 7;
    const int count = daysInMonth(displayYear_, displayMonth_);
    const CalendarDate today = todayDate();
    for (int index = 0; index < 42; ++index) {
        const int day = index - firstWeekday + 1;
        const bool valid = day >= 1 && day <= count;
        dayNumbers_[index] = valid ? day : 0;
        Button* button = dayButtons_[index];
        if (button == nullptr) {
            continue;
        }
        button->setVisible(valid);
        if (!valid) {
            continue;
        }
        button->setText(std::to_string(day));
        const bool selected = displayYear_ == date_.year &&
                              displayMonth_ == date_.month &&
                              day == date_.day;
        const bool isToday = displayYear_ == today.year &&
                             displayMonth_ == today.month &&
                             day == today.day;
        button->setStyle(dayStyle(selected, isToday));
    }
}

void DatePicker::shiftMonth(int delta) {
    displayMonth_ += delta;
    while (displayMonth_ < 1) {
        displayMonth_ = 12;
        --displayYear_;
    }
    while (displayMonth_ > 12) {
        displayMonth_ = 1;
        ++displayYear_;
    }
    displayYear_ = std::clamp(displayYear_, minimumYear_, maximumYear_);
    updateCalendar();
}

void DatePicker::openPopup() {
    if (!ensurePopup()) {
        return;
    }
    displayYear_ = date_.year;
    displayMonth_ = date_.month;
    updateCalendar();

    const Point origin = mapToWindow({0.0f, height()});
    Window* owner = window();
    float y = origin.y;
    if (owner != nullptr && y + kCalendarHeight > owner->height()) {
        y = std::max(0.0f, origin.y - kCalendarHeight - height() - 4.0f);
    }
    const float x = owner != nullptr
                        ? std::max(0.0f,
                                   std::min(origin.x, owner->width() - kCalendarWidth))
                        : origin.x;
    popup_->open({x, y, kCalendarWidth, kCalendarHeight});
    owner->setFocusWidget(this);
}

void DatePicker::onPaint(Painter& painter) {
    const float radius = std::max(
        0.0f, std::min(Theme::controlRadius(style_.cornerRadius, width(), height()),
                       std::min(width(), height()) * 0.5f));
    painter.fillRoundRect({0.0f, 0.0f, width(), height()}, radius, style_.background);
    const float frameWidth = Theme::borderWidth(hasFocus() ? 1.5f : 1.0f);
    painter.strokeRoundRect({frameWidth * 0.5f, frameWidth * 0.5f,
                             std::max(0.0f, width() - frameWidth),
                             std::max(0.0f, height() - frameWidth)},
                            std::max(0.0f, radius - frameWidth * 0.5f),
                            hasFocus() ? style_.focusBorder : style_.border,
                            frameWidth);

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d",
                  date_.year, date_.month, date_.day);
    TextStyle text;
    text.font = style_.font;
    text.color = style_.text;
    text.align = TextAlign::Left;
    text.valign = TextVAlign::Middle;
    painter.drawText(buffer,
                     {12.0f, 0.0f, std::max(0.0f, width() - 40.0f), height()},
                     text);

    const float cx = width() - 18.0f;
    const float cy = height() * 0.5f;
    painter.drawLine({cx - 4.0f, cy - 2.0f}, {cx, cy + 2.0f}, style_.arrow, 1.3f);
    painter.drawLine({cx, cy + 2.0f}, {cx + 4.0f, cy - 2.0f}, style_.arrow, 1.3f);
}

bool DatePicker::onMouseDown(MouseEvent& event) {
    if (!enabled() || event.button != MouseButton::Left) {
        return false;
    }
    setFocus();
    openPopup();
    return true;
}

bool DatePicker::onKeyDown(KeyEvent& event) {
    if (!enabled()) {
        return false;
    }
    if (event.key == Key::Space || event.key == Key::Enter) {
        openPopup();
        return true;
    }
    return false;
}

void DatePicker::onFocusIn() {
    invalidate();
}

void DatePicker::onFocusOut() {
    invalidate();
}

}  // namespace crui
