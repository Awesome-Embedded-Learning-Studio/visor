/**
 * @file event_wire.hpp
 * @brief The Cinux event wire: the kernel's event words translated into the
 * core's Event.
 */

#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"

namespace visor::host::cinux {

/**
 * The /dev/event0 wire format, one event per read. The field layout mirrors
 * the kernel's event record (kernel/gui/event.hpp in the CinuxOS tree); visor
 * owns this mirror so the adapter reads raw bytes and translates, and a
 * layout drift shows up as a failed translation, not a silent misparse.
 */
enum class WireType : std::uint8_t {
    Move = 0,
    MouseDown = 1,
    MouseUp = 2,
    KeyDown = 3,
    KeyUp = 4,
};

/**
 * @brief The mouse word of the wire: absolute position, relative motion and
 * the button state after the packet (bits 0, 1 and 2 are left, right and
 * middle). A release does not identify the button that went up.
 */
struct WireMouse {
    std::int32_t x;
    std::int32_t y;
    std::int32_t dx;
    std::int32_t dy;
    std::uint8_t buttons;
    bool left;
    bool right;
    bool middle;
};

/**
 * @brief The key word of the wire: one press or release with its modifiers
 * and, when the kernel filled one, the ASCII byte.
 */
struct WireKey {
    char ascii;
    std::uint8_t scancode;
    bool pressed;
    bool shift;
    bool ctrl;
    bool alt;
};

/**
 * @brief One word off the wire: the type discriminant and the payload it
 * selects from the union.
 */
struct WireEvent {
    WireType type;
    union {
        WireMouse mouse;
        WireKey key;
    };
};

/**
 * @brief Tracks button edges on one Cinux input stream. Start each stream empty.
 */
struct WireState {
    std::array<bool, 3> held{}; ///< Last reported edges in kernel order: left, right, middle.
};

/**
 * @brief Translates one event from a stream, pairing releases with earlier presses.
 *
 * Each mouse packet may emit a move and several button edges carrying the same
 * snapshot. Only a matching edge updates the state. Printable ASCII takes
 * precedence over a scancode. Escape is normalized on both press and release.
 *
 * @param[in,out] state Button history for this stream, independent of other streams.
 * @param[in] wire One record read from the device.
 * @return The translated event, or nothing for unknown words or unmatched edges.
 */
[[nodiscard]] std::optional<host::Event> translate_event(WireState& state,
                                                         const WireEvent& wire) noexcept;

/**
 * @brief Translates a standalone record without button history.
 *
 * This compatibility form treats the reported button as the changed one,
 * defaulting to the primary button when none is specified. Use the overload
 * taking WireState for kernel streams: an all-clear release alone is ambiguous.
 *
 * @return The translated Event, or nothing when the word carries no event
 * the core names.
 */
[[nodiscard]] std::optional<host::Event> translate_event(const WireEvent& wire) noexcept;

/**
 * @brief The scancode half of the translation table.
 * The scancode half of the table, exposed for the adapter's documentation
 * and the judgments: which raw codes map onto the core's named keys.
 * @return The core's named code for the scancode, or nothing when the table
 * holds no entry.
 */
[[nodiscard]] std::optional<std::uint32_t> named_key_for(std::uint8_t scancode) noexcept;

} // namespace visor::host::cinux
