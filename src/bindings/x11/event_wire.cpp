#include "visor/bindings/x11/event_wire.hpp"

#include <cstdint>
#include <optional>
#include <utility>

#include <aex/container/keymap.hpp>

#include <X11/X.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

#include "../event_wire_detail.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"

namespace visor::host::x11 {
namespace {

// The keysyms the core names map onto their named codes. Escape, Backspace,
// Tab and Enter keep the evdev numbers. The arrows take the out-of-band
// values because the keysym numbers for them (0xff52 band) are not what the
// core compares -- this table is the bridge between the two encodings.
using NamedKey = std::pair<std::uint32_t, std::uint32_t>;
constexpr aex::container::KeyMap kNamedKeys{
    NamedKey{XK_Escape, kKeyEscape}, NamedKey{XK_BackSpace, kKeyBackspace},
    NamedKey{XK_Tab, kKeyTab},       NamedKey{XK_Return, kKeyEnter},
    NamedKey{XK_Up, kKeyUp},         NamedKey{XK_Down, kKeyDown},
    NamedKey{XK_Left, kKeyLeft},     NamedKey{XK_Right, kKeyRight},
};

// The X mask words and the shared helper's layout agree bit for bit; the
// assert keeps a header drift from silently flipping a flag.
static_assert(ShiftMask == 0x01 && ControlMask == 0x04 && Mod1Mask == 0x08 && Mod4Mask == 0x40);

host::Modifiers modifiers_from_state(unsigned int state) noexcept {
    return detail::modifiers_from_mask(state, ShiftMask, ControlMask, Mod1Mask, Mod4Mask);
}

// Xlib's button numbers pass through directly to the core.
static_assert(Button1 == kPointerPrimary && Button2 == kPointerMiddle &&
              Button3 == kPointerSecondary);

// Xlib names Button1 through Button5 only. Horizontal wheel buttons 6 and 7
// are still part of the X core button band, so the translator names them
// locally rather than inventing Xlib symbols.
constexpr unsigned int kWheelLeft = 6;
constexpr unsigned int kWheelRight = 7;

} // namespace

std::optional<host::Event> translate_key(std::uint32_t keysym, bool pressed,
                                         unsigned int state) noexcept {
    // Printable ASCII keysyms are their own code points -- the text-host
    // convention, space included (0x20, not the evdev 57).
    const auto code =
        keysym >= 0x20 && keysym <= 0x7e ? std::optional{keysym} : kNamedKeys.find(keysym);
    if (!code.has_value()) {
        return std::nullopt;
    }
    const host::Modifiers modifiers = modifiers_from_state(state);
    if (pressed) {
        return host::Event{host::KeyDown{.code = *code, .modifiers = modifiers}};
    }
    return host::Event{host::KeyUp{.code = *code, .modifiers = modifiers}};
}

std::optional<host::Event> translate_button(const XButtonEvent& event) noexcept {
    const host::Modifiers modifiers = modifiers_from_state(event.state);
    const base::PointI pos{event.x, event.y};

    if (event.button >= Button4 && event.button <= kWheelRight) {
        if (event.type != ButtonPress) {
            return std::nullopt; // the release of a wheel notch is not a second notch
        }
        std::int32_t dx = 0;
        std::int32_t dy = 0;
        switch (event.button) {
            case Button4:
                dy = -1;
                break;
            case Button5:
                dy = 1;
                break;
            case kWheelLeft:
                dx = -1;
                break;
            case kWheelRight:
                dx = 1;
                break;
            default:
                return std::nullopt;
        }
        return host::Event{
            host::PointerWheel{.dx = dx, .dy = dy, .pos = pos, .modifiers = modifiers}};
    }

    if (event.button < Button1 || event.button > Button3) {
        return std::nullopt;
    }
    if (event.type == ButtonPress) {
        return host::Event{
            host::PointerDown{.button = event.button, .pos = pos, .modifiers = modifiers}};
    }
    if (event.type == ButtonRelease) {
        return host::Event{host::PointerUp{.button = event.button, .pos = pos}};
    }
    return std::nullopt;
}

host::Event translate_motion(const XMotionEvent& event) noexcept {
    return host::Event{host::PointerMove{.pos = base::PointI{event.x, event.y}}};
}

} // namespace visor::host::x11
