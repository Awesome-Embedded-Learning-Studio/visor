/**
 * @file rounded.hpp
 * @brief Scanline geometry shared by rounded fills, frames and clipped painters.
 */
#pragma once

#include "visor/base/geometry/rect.hpp"
#include "visor/ui/style/theme.hpp"

#include <algorithm>
#include <limits>

namespace visor::ui {

/**
 * @brief Finds the horizontal span of a rounded rectangle at a zero-based row.
 *
 * The first pixel inside the corner disc satisfies (r-x)^2 + (r-y)^2 <= r^2.
 * Each radius is capped at half the shorter dimension before testing the disc.
 * @return Scene coordinates, or an empty rectangle for a missing row, empty span
 * or rectangle whose half-open endpoints cannot be represented.
 */
[[nodiscard]] constexpr base::RectI rounded_row(base::RectI area, const CornerRadius& corners,
                                                int row) noexcept {
    constexpr int limit = std::numeric_limits<int>::max();
    if (area.is_empty() || row < 0 || row >= area.size.h || area.pos.x > limit - area.size.w ||
        area.pos.y > limit - area.size.h) {
        return {};
    }
    const int bottom = area.size.h - 1 - row;
    const bool upper = row <= bottom;
    const int depth = std::min(row, bottom);
    const int cap = std::min(area.size.w, area.size.h) / 2;
    const auto inset = [depth, cap](int radius) {
        const int r = std::min(radius, cap);
        if (depth >= r) {
            return 0;
        }
        const int dy = r - depth;
        int left = 0;
        int right = r;
        while (left < right) {
            const int mid = (left + right) / 2;
            const int dx = r - mid;
            if ((dx * dx) + (dy * dy) <= r * r) {
                right = mid;
            } else {
                left = mid + 1;
            }
        }
        return left;
    };
    const int left = inset(upper ? corners.top_left : corners.bottom_left);
    const int right = inset(upper ? corners.top_right : corners.bottom_right);
    return {
        .pos = {area.pos.x + left, area.pos.y + row},
        .size = {.w = area.size.w - left - right, .h = 1},
    };
}

} // namespace visor::ui
