/**
 * @file pointer_words.hpp
 * @brief The pointer words of the event vocabulary: moves, button presses
 * and releases, and wheel turns.
 */

#pragma once

#include <cstdint>

#include "visor/base/geometry/point.hpp"
#include "visor/bindings/events/modifiers.hpp"

namespace visor::host {

/** @brief The primary mouse button (normally left), also used for touch. */
inline constexpr std::uint32_t kPointerPrimary = 1;
/** @brief The middle mouse button, distinct from turning the wheel. */
inline constexpr std::uint32_t kPointerMiddle = 2;
/** @brief The secondary mouse button (normally right) for context actions. */
inline constexpr std::uint32_t kPointerSecondary = 3;

/** @brief The pointer moved. pos is in canvas coordinates. */
struct PointerMove {
    base::PointI pos;
};

/** @brief A pointer button went down at pos. Hosts share the button numbers above. */
struct PointerDown {
    std::uint32_t button;
    base::PointI pos;
    Modifiers modifiers{};
};

/**
 * @brief A pointer button came back up at pos, closing the PointerDown that
 * carried the same button.
 */
struct PointerUp {
    std::uint32_t button;
    base::PointI pos;
};

/**
 * @brief A wheel turned at pos. dx and dy are detents, not pixels and not
 * lines: one physical notch is one unit. dy is positive when the
 * wheel turns toward the user (content moves down), dx is positive to
 * the right. A value of two is two notches in one word, not two words.
 */
struct PointerWheel {
    std::int32_t dx = 0;
    std::int32_t dy = 0;
    base::PointI pos;
    Modifiers modifiers{};
};

} // namespace visor::host
