#include "visor/bindings/wayland/event_wire.hpp"

#include <cstdint>
#include <optional>

#include "../event_wire_detail.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"

namespace visor::host::wayland {
namespace {

std::optional<std::uint32_t> named_key(std::uint32_t code) noexcept {
    return detail::named_arrow_key(code);
}

std::optional<std::uint32_t> button_number(std::uint32_t button) noexcept {
    switch (button) {
        case kButtonLeft:
            return host::kPointerPrimary;
        case kButtonRight:
            return host::kPointerSecondary;
        case kButtonMiddle:
            return host::kPointerMiddle;
        default:
            return std::nullopt;
    }
}

} // namespace

// The protocol's mask words and the shared helper's layout agree bit for
// bit; the assert keeps a header drift from silently flipping a flag.
static_assert(kModShift == 0x01 && kModControl == 0x04 && kModAlt == 0x08 && kModSuper == 0x40);

host::Modifiers translate_modifiers(std::uint32_t xkb_mask) noexcept {
    return detail::modifiers_from_mask(xkb_mask, kModShift, kModControl, kModAlt, kModSuper);
}

std::optional<host::Event> translate_key(std::uint32_t code, bool pressed,
                                         host::Modifiers modifiers) noexcept {
    // No refusal branch exists on purpose: the evdev code space is small and
    // the core treats every unnamed code as opaque, so an unknown key is a
    // word worth carrying, not noise to drop.
    const std::uint32_t named = named_key(code).value_or(code);
    if (pressed) {
        return host::Event{host::KeyDown{.code = named, .modifiers = modifiers}};
    }
    return host::Event{host::KeyUp{.code = named, .modifiers = modifiers}};
}

std::optional<host::Event> translate_button(std::uint32_t button, bool pressed, base::PointI pos,
                                            host::Modifiers modifiers) noexcept {
    const auto number = button_number(button);
    if (!number.has_value()) {
        return std::nullopt;
    }
    if (pressed) {
        return host::Event{
            host::PointerDown{.button = *number, .pos = pos, .modifiers = modifiers}};
    }
    return host::Event{host::PointerUp{.button = *number, .pos = pos}};
}

host::Event translate_motion(base::PointI pos) noexcept {
    return host::Event{host::PointerMove{.pos = pos}};
}

std::optional<host::Event> translate_wheel(int horizontal_steps, int vertical_steps,
                                           base::PointI pos, host::Modifiers modifiers) noexcept {
    if (horizontal_steps == 0 && vertical_steps == 0) {
        return std::nullopt;
    }
    return host::Event{host::PointerWheel{
        .dx = horizontal_steps,
        .dy = vertical_steps,
        .pos = pos,
        .modifiers = modifiers,
    }};
}

} // namespace visor::host::wayland
