/**
 * @file point_helper.hpp
 * @brief Offset arithmetic between points and sizes.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"

namespace visor::base {

/**
 * @brief Moves a point by a size: x advances by w, y by h.
 * Other offset directions can be gained the same way when a caller needs one.
 * @return The moved point.
 */
template <Arithmetic T>
[[nodiscard]] constexpr Point<T> offset(const Point<T>& p, const Size<T>& s) {
    return {p.x + s.w, p.y + s.h};
}

/**
 * @brief Offsets a point by a size, the pos + size spelling.
 * The exclusive bottom-right corner reads as plain arithmetic: pos + size.
 * @return The offset point.
 */
template <Arithmetic T>
[[nodiscard]] constexpr Point<T> operator+(const Point<T>& p, const Size<T>& s) {
    return offset(p, s);
}

/**
 * @brief Offsets a point by a size in reverse, the pos - size spelling.
 * Other offset directions can be gained the same way when a caller needs one.
 * @return The offset point.
 */
template <Arithmetic T>
[[nodiscard]] constexpr Point<T> operator-(const Point<T>& p, const Size<T>& s) {
    return {p.x - s.w, p.y - s.h};
}

} // namespace visor::base
