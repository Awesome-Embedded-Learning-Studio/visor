#include "visor/ui/primitives/separator/separator.hpp"

#include <algorithm>
#include <limits>

#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

Separator::Separator(base::RectI bounds, Orientation orientation, canvas::ColorRole role) noexcept
    : Widget(bounds), orientation_(orientation), role_(role) {}

void Separator::set_orientation(Orientation orientation) noexcept {
    if (orientation_ != orientation) {
        orientation_ = orientation;
        invalidate(bounds());
    }
}

void Separator::set_color(canvas::ColorRole role) noexcept {
    if (role_ != role) {
        role_ = role;
        invalidate(bounds());
    }
}

void Separator::set_thickness(int thickness) noexcept {
    const int pixels = std::max(0, thickness);
    if (thickness_ != pixels) {
        thickness_ = pixels;
        invalidate(bounds());
    }
}

void Separator::on_draw(const Painter& painter) const noexcept {
    auto rule = bounds();
    if (rule.is_empty() || thickness_ == 0) {
        return;
    }
    const bool horizontal = orientation_ == Orientation::Horizontal;
    int& start = horizontal ? rule.pos.y : rule.pos.x;
    int& extent = horizontal ? rule.size.h : rule.size.w;
    const int width = std::min(thickness_, extent);
    const int offset = (extent - width) / 2;
    if (start > std::numeric_limits<int>::max() - offset) {
        return;
    }
    start += offset;
    extent = width;
    painter.fill(rule, role_);
}

} // namespace visor::ui
