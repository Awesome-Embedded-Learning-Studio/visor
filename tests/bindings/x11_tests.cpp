#include "cases.hpp"
#include "testing.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/bindings/x11/event_wire.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <variant>

#include <X11/X.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

void run_x11_tests() {
    using visor::host::KeyDown;
    using visor::host::KeyUp;
    using visor::host::PointerDown;
    using visor::host::PointerMove;
    using visor::host::PointerUp;
    using visor::host::PointerWheel;

    // The printable band rides the code-point convention unchanged: 'a' goes
    // down as 0x61, '9' comes up as 57 -- the same number kKeySpace wears
    // under evdev, each consumer reading its own meaning.
    {
        const auto a = visor::host::x11::translate_key(XK_a, true, 0);
        VISOR_CHECK(a.has_value());
        if (a.has_value()) {
            VISOR_CHECK(std::holds_alternative<KeyDown>(*a));
            VISOR_CHECK_EQ(std::get<KeyDown>(*a).code, 0x61U);
        }

        const auto nine = visor::host::x11::translate_key(XK_9, false, 0);
        VISOR_CHECK(nine.has_value());
        if (nine.has_value()) {
            VISOR_CHECK(std::holds_alternative<KeyUp>(*nine));
            VISOR_CHECK_EQ(std::get<KeyUp>(*nine).code, 57U); // '9' as a code point
        }
    }

    // Space is the duality's live wire: a text host types the space bar as
    // its code point 0x20, the number activation consumers accept beside the
    // evdev 57 -- not kKeySpace's number.
    {
        const auto space = visor::host::x11::translate_key(XK_space, true, 0);
        VISOR_CHECK(space.has_value());
        if (space.has_value()) {
            VISOR_CHECK(std::holds_alternative<KeyDown>(*space));
            VISOR_CHECK_EQ(std::get<KeyDown>(*space).code, visor::host::kCharSpace);
        }
    }

    // The X state mask rides the key word as four named flags.
    {
        const auto ctrl_alt = visor::host::x11::translate_key(XK_a, true, ControlMask | Mod1Mask);
        VISOR_CHECK(ctrl_alt.has_value());
        if (ctrl_alt.has_value()) {
            const auto& key = std::get<KeyDown>(*ctrl_alt);
            VISOR_CHECK(key.modifiers.ctrl);
            VISOR_CHECK(key.modifiers.alt);
            VISOR_CHECK(!key.modifiers.shift);
            VISOR_CHECK(!key.modifiers.super);
        }
    }

    // Both edges carry the same named code, including Escape and the arrows.
    {
        struct NamedKey {
            std::uint32_t keysym;
            std::uint32_t code;
        };
        const std::array<NamedKey, 8> keys{
            {
                {.keysym = XK_Escape, .code = visor::host::kKeyEscape},
                {.keysym = XK_BackSpace, .code = visor::host::kKeyBackspace},
                {.keysym = XK_Tab, .code = visor::host::kKeyTab},
                {.keysym = XK_Return, .code = visor::host::kKeyEnter},
                {.keysym = XK_Up, .code = visor::host::kKeyUp},
                {.keysym = XK_Down, .code = visor::host::kKeyDown},
                {.keysym = XK_Left, .code = visor::host::kKeyLeft},
                {.keysym = XK_Right, .code = visor::host::kKeyRight},
            },
        };
        for (const NamedKey& key : keys) {
            const auto down = visor::host::x11::translate_key(key.keysym, true, 0);
            VISOR_CHECK(down.has_value());
            if (down.has_value()) {
                VISOR_CHECK(std::holds_alternative<KeyDown>(*down));
                VISOR_CHECK_EQ(std::get<KeyDown>(*down).code, key.code);
            }
            const auto up = visor::host::x11::translate_key(key.keysym, false, 0);
            VISOR_CHECK(up.has_value());
            if (up.has_value()) {
                VISOR_CHECK(std::holds_alternative<KeyUp>(*up));
                VISOR_CHECK_EQ(std::get<KeyUp>(*up).code, key.code);
            }
        }
    }

    // The printable fast path ends at tilde. A wider keysym must not be
    // truncated to a known key, even when the low 16 bits match.
    {
        const auto tilde = visor::host::x11::translate_key(XK_asciitilde, true, 0);
        const auto* key = tilde ? std::get_if<KeyDown>(&*tilde) : nullptr;
        VISOR_CHECK(key != nullptr);
        if (key != nullptr) {
            VISOR_CHECK_EQ(key->code, 0x7eU);
        }
        VISOR_CHECK(!visor::host::x11::translate_key(0x1f, false, 0).has_value());
        VISOR_CHECK(!visor::host::x11::translate_key(0x7f, true, 0).has_value());
        VISOR_CHECK(!visor::host::x11::translate_key(0x1'0000U + XK_Left, true, 0).has_value());
    }

    // Words the table does not know drop to nothing: function keys, keypad
    // variants (KP_Enter and KP_Space wait for a later layer), and the void
    // zero.
    {
        VISOR_CHECK(!visor::host::x11::translate_key(XK_F1, true, 0).has_value());
        VISOR_CHECK(!visor::host::x11::translate_key(XK_KP_Enter, true, 0).has_value());
        VISOR_CHECK(!visor::host::x11::translate_key(XK_KP_Space, false, 0).has_value());
        VISOR_CHECK(!visor::host::x11::translate_key(0, true, 0).has_value());
    }

    // The three pointer buttons preserve their number on both edges. The
    // wheel is a scroll, not another button.
    {
        XButtonEvent word{};
        for (const unsigned int button : {Button1, Button2, Button3}) {
            word.type = ButtonPress;
            word.button = button;
            word.x = 12;
            word.y = 34;
            word.state = ShiftMask;
            const auto down = visor::host::x11::translate_button(word);
            VISOR_CHECK(down.has_value());
            if (down) {
                VISOR_CHECK_EQ(std::get<PointerDown>(*down).button, button);
                VISOR_CHECK_EQ(std::get<PointerDown>(*down).pos.x, 12);
                VISOR_CHECK_EQ(std::get<PointerDown>(*down).pos.y, 34);
                VISOR_CHECK(std::get<PointerDown>(*down).modifiers.shift);
            }
            word.type = ButtonRelease;
            word.x = 0;
            word.y = 0;
            const auto up = visor::host::x11::translate_button(word);
            VISOR_CHECK(up.has_value());
            if (up) {
                VISOR_CHECK_EQ(std::get<PointerUp>(*up).button, button);
            }
        }

        word.type = ButtonPress;
        word.button = Button4; // the wheel, one notch up
        word.state = ControlMask;
        const auto wheel_up = visor::host::x11::translate_button(word);
        VISOR_CHECK(wheel_up.has_value());
        if (wheel_up.has_value()) {
            VISOR_CHECK(std::holds_alternative<PointerWheel>(*wheel_up));
            const auto& wheel = std::get<PointerWheel>(*wheel_up);
            VISOR_CHECK_EQ(wheel.dx, 0);
            VISOR_CHECK_EQ(wheel.dy, -1);
            VISOR_CHECK(wheel.modifiers.ctrl);
            VISOR_CHECK(!wheel.modifiers.shift);
        }

        word.button = Button5; // one notch down
        const auto wheel_down = visor::host::x11::translate_button(word);
        VISOR_CHECK(wheel_down.has_value());
        if (wheel_down.has_value()) {
            VISOR_CHECK_EQ(std::get<PointerWheel>(*wheel_down).dy, 1);
        }

        word.button = 6; // one notch left
        const auto wheel_left = visor::host::x11::translate_button(word);
        VISOR_CHECK(wheel_left.has_value());
        if (wheel_left.has_value()) {
            VISOR_CHECK_EQ(std::get<PointerWheel>(*wheel_left).dx, -1);
        }

        word.button = 7; // one notch right
        const auto wheel_right = visor::host::x11::translate_button(word);
        VISOR_CHECK(wheel_right.has_value());
        if (wheel_right.has_value()) {
            VISOR_CHECK_EQ(std::get<PointerWheel>(*wheel_right).dx, 1);
        }

        word.type = ButtonRelease;
        word.button = Button4; // a wheel release is not a second notch
        VISOR_CHECK(!visor::host::x11::translate_button(word).has_value());
    }

    // Motion passes through as the canvas coordinate: negative included, the
    // pointer can sit above or left of the window and the core clips the
    // word like any other out-of-bounds position.
    {
        XMotionEvent word{};
        word.x = 5;
        word.y = -3;
        const auto move = visor::host::x11::translate_motion(word);
        VISOR_CHECK(std::holds_alternative<PointerMove>(move));
        VISOR_CHECK_EQ(std::get<PointerMove>(move).pos.x, 5);
        VISOR_CHECK_EQ(std::get<PointerMove>(move).pos.y, -3);
    }
}
