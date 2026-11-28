#pragma once

#include "crui/geometry.h"

namespace crui {

enum class MouseButton { None, Left, Right, Middle };

enum class Key {
    Unknown,
    Tab,
    Enter,
    Escape,
    Space,
    Backspace,
    Delete,
    Insert,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    PageUp,
    PageDown,
    A,
    B,
    C,
    D,
    E,
    F,
    G,
    H,
    I,
    J,
    K,
    L,
    M,
    N,
    O,
    P,
    Q,
    R,
    S,
    T,
    U,
    V,
    W,
    X,
    Y,
    Z,
    Num0,
    Num1,
    Num2,
    Num3,
    Num4,
    Num5,
    Num6,
    Num7,
    Num8,
    Num9,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12
};

struct MouseEvent {
    Point position;        // Relative to the receiving widget.
    Point windowPosition;  // Relative to the client area, in DIPs.
    MouseButton button = MouseButton::None;
    int clickCount = 1;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
};

struct WheelEvent {
    Point position;
    Point windowPosition;
    float delta = 0.0f;  // Positive means scroll up / away from the user.
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
};

struct KeyEvent {
    Key key = Key::Unknown;
    bool repeat = false;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
};

enum class FocusPolicy {
    None,
    ClickFocus,
    TabFocus,
    StrongFocus,
};

enum class Cursor {
    Default,  // Inherit from the parent widget.
    Arrow,
    Hand,
    IBeam,
    SizeHorizontal,
    SizeVertical,
    Cross,
};

}  // namespace crui
