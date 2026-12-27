#include "visor/bindings/cinux/event_wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include <aex/container/keymap.hpp>

#include "visor/base/bit_ops/bitmask.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"

namespace visor::host::cinux {
namespace {

// Set-1 make codes for the keys the kernel reports by scancode (no ASCII
// attached), plus the HID usage ids it emits for the arrows. The values the
// core names are deliberately NOT these numbers (the arrows' band would
// collide with printable ASCII), so the table is a true translation, not a
// pass-through. Only named keys live here, so a checked 16-bit value suffices
// even though the event itself can also carry a full code point.
constexpr aex::container::KeyMap kScancodeTable{
    std::pair{std::uint8_t{0x01}, std::uint16_t{host::kKeyEscape}},
    std::pair{std::uint8_t{0x0e}, std::uint16_t{host::kKeyBackspace}},
    std::pair{std::uint8_t{0x0f}, std::uint16_t{host::kKeyTab}},
    std::pair{std::uint8_t{0x1c}, std::uint16_t{host::kKeyEnter}},
    std::pair{std::uint8_t{0x39}, std::uint16_t{host::kKeySpace}},
    std::pair{std::uint8_t{0x4f}, std::uint16_t{host::kKeyRight}},
    std::pair{std::uint8_t{0x50}, std::uint16_t{host::kKeyLeft}},
    std::pair{std::uint8_t{0x51}, std::uint16_t{host::kKeyDown}},
    std::pair{std::uint8_t{0x52}, std::uint16_t{host::kKeyUp}},
};

// The driver sends one edge per changed button in this order. A move may
// arrive first with the same final snapshot, so never consume edges on move.
constexpr std::array kButtons{host::kPointerPrimary, host::kPointerSecondary, host::kPointerMiddle};

std::optional<std::uint32_t> changed_button(WireState* state, const WireMouse& mouse,
                                            bool pressed) noexcept {
    const base::bit::BitMask<std::uint8_t> mask{mouse.buttons};
    const std::array down{
        mouse.left || mask.has(base::bit::mask_bit<std::uint8_t>(0)),
        mouse.right || mask.has(base::bit::mask_bit<std::uint8_t>(1)),
        mouse.middle || mask.has(base::bit::mask_bit<std::uint8_t>(2)),
    };
    for (std::size_t i = 0; i < kButtons.size(); ++i) {
        if (state == nullptr) {
            if (down[i]) {
                return kButtons[i];
            }
        } else if (down[i] == pressed && state->held[i] != pressed) {
            state->held[i] = pressed;
            return kButtons[i];
        }
    }
    if (state == nullptr && mouse.buttons == 0) {
        return host::kPointerPrimary;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> key_code(const WireKey& key, bool released) noexcept {
    // The keyboard driver sends control characters on press, but only a
    // scancode on release. Both edges must use the same named key.
    switch (key.ascii) {
        case '\x1b':
            return host::kKeyEscape;
        case '\b':
            return host::kKeyBackspace;
        case '\t':
            return host::kKeyTab;
        case '\r':
        case '\n':
            return host::kKeyEnter;
        case 0:
            break;
        default:
            return static_cast<std::uint8_t>(key.ascii);
    }
    // Set-1 releases set the high bit. Some adapters already supply the make code.
    const base::bit::BitMask<std::uint8_t> scan{key.scancode};
    const auto named =
        named_key_for(released ? scan.extract({.low = 0, .width = 7}) : key.scancode);
    // Cinux is a text host. Match the ASCII press on both edges, even when
    // the wire carries no character. The raw table's 57 would type '9'.
    if (named == host::kKeySpace) {
        return host::kCharSpace;
    }
    return named;
}

std::optional<host::Event> translate(WireState* state, const WireEvent& wire) noexcept {
    switch (wire.type) {
        case WireType::Move:
            return host::Event{host::PointerMove{.pos = {wire.mouse.x, wire.mouse.y}}};
        case WireType::MouseDown:
        case WireType::MouseUp: {
            const bool pressed = wire.type == WireType::MouseDown;
            const auto button = changed_button(state, wire.mouse, pressed);
            if (!button) {
                return std::nullopt;
            }
            if (pressed) {
                return host::PointerDown{.button = *button, .pos = {wire.mouse.x, wire.mouse.y}};
            }
            return host::PointerUp{.button = *button, .pos = {wire.mouse.x, wire.mouse.y}};
        }
        case WireType::KeyDown:
        case WireType::KeyUp: {
            const auto code = key_code(wire.key, wire.type == WireType::KeyUp);
            if (!code) {
                return std::nullopt;
            }
            const host::Modifiers modifiers{
                .shift = wire.key.shift,
                .ctrl = wire.key.ctrl,
                .alt = wire.key.alt,
            };
            if (wire.type == WireType::KeyDown) {
                return host::Event{host::KeyDown{.code = *code, .modifiers = modifiers}};
            }
            return host::Event{host::KeyUp{.code = *code, .modifiers = modifiers}};
        }
    }
    return std::nullopt; // a type out of the wire's range
}

} // namespace

std::optional<std::uint32_t> named_key_for(std::uint8_t scancode) noexcept {
    return kScancodeTable.find(scancode);
}

std::optional<host::Event> translate_event(WireState& state, const WireEvent& wire) noexcept {
    return translate(&state, wire);
}

std::optional<host::Event> translate_event(const WireEvent& wire) noexcept {
    return translate(nullptr, wire);
}

} // namespace visor::host::cinux
