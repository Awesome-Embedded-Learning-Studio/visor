/**
 * @file event_wire_detail.hpp
 * @brief Translation logic shared by the platform event wires. Private to
 * src/bindings: nothing here is part of the public API.
 */

#pragma once

#include <cstdint>
#include <optional>

#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"

namespace visor::host::detail {

/**
 * The evdev arrow key codes, named here because both wires that consume them
 * speak the evdev numbering. The codes sit inside printable ASCII, so the
 * translators move the arrows onto the core's out-of-band key words -- the
 * collision B16 settled for every host.
 */
inline constexpr std::uint32_t kEvdevArrowUp = 103;
inline constexpr std::uint32_t kEvdevArrowLeft = 105;
inline constexpr std::uint32_t kEvdevArrowRight = 106;
inline constexpr std::uint32_t kEvdevArrowDown = 108;

/**
 * @brief Maps one evdev arrow code onto the core's out-of-band key word.
 * @return The core's key word, or nothing for any other code.
 */
[[nodiscard]] inline std::optional<std::uint32_t> named_arrow_key(std::uint32_t code) noexcept {
    switch (code) {
        case kEvdevArrowUp:
            return host::kKeyUp;
        case kEvdevArrowDown:
            return host::kKeyDown;
        case kEvdevArrowLeft:
            return host::kKeyLeft;
        case kEvdevArrowRight:
            return host::kKeyRight;
        default:
            return std::nullopt;
    }
}

/**
 * @brief Splits a platform modifier mask into the core's named flags.
 *
 * The four bits arrive in the caller's own vocabulary. The two wires that
 * share this helper carry the same layout -- shift 1<<0, control 1<<2,
 * alt/mod1 1<<3, super/mod4 1<<6 -- and each caller static_asserts its own
 * words against that layout, so a platform that ever drifts fails to compile
 * instead of translating the wrong flag.
 */
[[nodiscard]] inline host::Modifiers modifiers_from_mask(std::uint32_t mask, std::uint32_t shift,
                                                         std::uint32_t ctrl, std::uint32_t alt,
                                                         std::uint32_t super) noexcept {
    return host::Modifiers{
        .shift = (mask & shift) != 0,
        .ctrl = (mask & ctrl) != 0,
        .alt = (mask & alt) != 0,
        .super = (mask & super) != 0,
    };
}

} // namespace visor::host::detail
