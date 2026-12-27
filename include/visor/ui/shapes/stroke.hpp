/**
 * @file stroke.hpp
 * @brief Integer line strokes over the Painter seam, shared by every
 * self-drawing widget and example.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/shapes/shapes.hpp"

#include <cstdint>

namespace visor::ui {

/**
 * @brief Walks a straight segment between two points with Bresenham's
 * integer algorithm and hands every step to a caller-supplied brush.
 *
 * The walk visits both endpoints, so a one-point segment paints once.
 * The callback has no window. Walks of more than 65,536 points are rejected
 * before the first callback. Use draw_line to clip longer segments to a painter.
 *
 * @param[in] from First endpoint, visited first.
 * @param[in] to Second endpoint, visited last.
 * @param[in] brush Called once per step with the step's pixel position.
 */
template <typename Brush>
constexpr void walk_segment(base::PointI from, base::PointI to, Brush&& brush) noexcept {
    int x = from.x;
    int y = from.y;
    auto dx = std::int64_t{to.x} - x;
    auto dy = std::int64_t{to.y} - y;
    const int step_x = dx < 0 ? -1 : 1;
    const int step_y = dy < 0 ? -1 : 1;
    if (dx < 0) {
        dx = -dx;
    }
    if (dy < 0) {
        dy = -dy;
    }
    if (dx >= kMaxUnclippedSteps || dy >= kMaxUnclippedSteps) {
        return;
    }
    auto error = dx - dy;
    while (true) {
        brush(base::PointI{x, y});
        if (x == to.x && y == to.y) {
            return;
        }
        const auto twice = 2 * error;
        if (twice > -dy) {
            error -= dy;
            x += step_x;
        }
        if (twice < dx) {
            error += dx;
            y += step_y;
        }
    }
}

/**
 * @brief Paints a straight segment with a two-by-two square brush in one
 * color role.
 *
 * The thick stroke the Knob's pointer and the signal scope's trace share:
 * a one-pixel line vanishes against a dithered ground at small dial sizes,
 * and the square brush keeps the stroke readable without a width parameter.
 * Both endpoints are painted, a segment whose ends coincide paints one square.
 *
 * @param[in] from First endpoint.
 * @param[in] to Second endpoint.
 * @param[in] role The color role every pixel of the stroke takes.
 */
inline void paint_segment(const Painter& painter, base::PointI from, base::PointI to,
                          canvas::ColorRole role) noexcept {
    draw_line(painter, from, to, role, {.width = 2});
}

} // namespace visor::ui
