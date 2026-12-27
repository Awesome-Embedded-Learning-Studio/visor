#include "visor/ui/painter/painter.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/draw/pixel_source.hpp"

#include <cstddef>
#include <cstdint>

namespace visor::ui {

void Painter::draw_coverage(base::PointI at, const draw::CoverageBitmap& source,
                            canvas::ColorRole role) const noexcept {
    constexpr std::uint8_t half_coverage = 128;
    const auto clip = visible_bounds().value_or(base::RectI{.pos = at, .size = source.size});
    const auto visible = draw::pixel_region(at, source.size, clip, 1);
    if (visible.is_empty() || source.pixels == nullptr) {
        return;
    }
    for (int y = visible.pos.y; y < visible.pos.y + visible.size.h; ++y) {
        const auto row = source.row(y);
        for (int x = visible.pos.x; x < visible.pos.x + visible.size.w; ++x) {
            if (row[static_cast<std::size_t>(x)] >= half_coverage) {
                plot({at.x + x, at.y + y}, role);
            }
        }
    }
}

} // namespace visor::ui
