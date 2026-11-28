/**
 * @file rect.hpp
 * @brief Half-open rectangle vocabulary shared by geometry, canvas and UI.
 */

#pragma once

#include <concepts>

#include "visor/base/concepts/arithmetic.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"

namespace visor::base {
/**
 * @brief Axis-aligned rectangle on a half-open area: it covers [x, x+w) x [y, y+h).
 * A width or height of zero or less means an empty rectangle.
 */
template <Arithmetic T>
struct Rect {
    Point<T> pos{};
    Size<T> size{};

    /** @brief Equal when position and size match. */
    constexpr bool operator==(const Rect&) const = default;

    /**
     * @brief Reports whether the rectangle covers no area.
     * @return True when width or height is zero or less.
     */
    [[nodiscard]] constexpr bool is_empty() const { return size.w <= 0 || size.h <= 0; }

    /**
     * @brief Reports whether a point falls inside the half-open area.
     * @return True when the point lies inside; right and bottom edges excluded.
     */
    [[nodiscard]] constexpr bool contains(const Point<T>& p) const {
        return p.x >= pos.x && p.x < pos.x + size.w && p.y >= pos.y && p.y < pos.y + size.h;
    }
};

/** @brief Rectangle over integer coordinates. */
using RectI = Rect<int>;
/** @brief Rectangle over float coordinates. */
using RectF = Rect<float>;
/** @brief Rectangle over double coordinates. */
using RectD = Rect<double>;

} // namespace visor::base
