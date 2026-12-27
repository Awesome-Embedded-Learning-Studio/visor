#include "visor/ui/primitives/rectangle/rectangle.hpp"

#include <algorithm>

#include "visor/canvas/color.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/shapes/shapes.hpp"
#include "visor/ui/style/theme.hpp"

namespace visor::ui {

void Rectangle::set_fill(canvas::ColorRole role) noexcept {
    if (fill != role) {
        fill = role;
        invalidate(bounds());
    }
}

void Rectangle::set_border(canvas::ColorRole role, int width) noexcept {
    const int pixels = std::max(0, width);
    if (border_width_ != pixels || (pixels > 0 && border_ != role)) {
        border_ = role;
        border_width_ = pixels;
        invalidate(bounds());
    }
}

void Rectangle::set_corner_radius(CornerRadius corners) noexcept {
    if (corners_ != corners) {
        corners_ = corners;
        invalidate(bounds());
    }
}

void Rectangle::on_draw(const Painter& painter) const noexcept {
    const auto area = bounds();
    if (corners_ == CornerRadius{}) {
        painter.fill(area, fill);
    } else {
        painter.fill_rounded(area, fill, corners_);
    }
    if (border_width_ > 0) {
        draw_rounded_rect(painter, area, border_, corners_, border_width_);
    }
}

} // namespace visor::ui
