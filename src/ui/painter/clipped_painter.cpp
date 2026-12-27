#include "visor/ui/painter/clipped_painter.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/shapes/rounded.hpp"
#include "visor/ui/style/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace visor::ui {
namespace {

using Wide = std::int64_t;

// A point must fit in both coordinate systems. Intersect before translating so
// even a clip or offset at INT_MIN cannot wrap back into the drawable window.
[[nodiscard]] base::RectI local_window(const Painter& parent, base::RectI clip,
                                       base::PointI offset) noexcept {
    const auto bounds = parent.visible_bounds().value_or(clip);
    const auto part = draw::pixel_region(clip.pos, clip.size, bounds, 1);
    constexpr Wide first = std::numeric_limits<int>::min();
    constexpr Wide span = std::numeric_limits<int>::max() - first + 1;
    constexpr base::Rect<Wide> domain{.pos = {first, first}, .size = {.w = span, .h = span}};
    const base::Rect<Wide> local{
        .pos = base::Point<Wide>{clip.pos + part.pos} - base::Point<Wide>{offset},
        .size = {.w = part.size.w, .h = part.size.h},
    };
    const auto window = base::intersect(local, domain);
    if (window.is_empty()) {
        return {};
    }
    return {
        .pos = base::PointI{window.pos},
        .size = {.w = static_cast<int>(window.size.w), .h = static_cast<int>(window.size.h)},
    };
}

[[nodiscard]] bool contains(base::RectI window, base::PointI at, Wide width = 1,
                            Wide height = 1) noexcept {
    const auto local = base::Point<Wide>{at} - base::Point<Wide>{window.pos};
    return local.x >= 0 && local.y >= 0 && local.x + width <= window.size.w &&
           local.y + height <= window.size.h;
}

} // namespace

ClippedPainter::ClippedPainter(const Painter& painter, base::RectI clip,
                               base::PointI offset) noexcept
    : parent_{painter}, window_{local_window(painter, clip, offset)}, offset_{offset} {}

std::optional<base::RectI> ClippedPainter::visible_bounds() const noexcept {
    return window_;
}

void ClippedPainter::fill(base::RectI area, canvas::ColorRole role) const noexcept {
    const auto part = draw::pixel_region(area.pos, area.size, window_, 1);
    if (!part.is_empty()) {
        parent_.fill({.pos = area.pos + part.pos + offset_, .size = part.size}, role);
    }
}

void ClippedPainter::fill(base::RectI area, canvas::Ink ink) const noexcept {
    const auto part = draw::pixel_region(area.pos, area.size, window_, 1);
    if (!part.is_empty()) {
        parent_.fill({.pos = area.pos + part.pos + offset_, .size = part.size}, ink);
    }
}

void ClippedPainter::plot(base::PointI at, canvas::ColorRole role) const noexcept {
    if (contains(window_, at)) {
        parent_.plot(at + offset_, role);
    }
}

void ClippedPainter::plot(base::PointI at, canvas::Ink ink) const noexcept {
    if (contains(window_, at)) {
        parent_.plot(at + offset_, ink);
    }
}

void ClippedPainter::draw_pixels(base::PointI at, const draw::PixelSource& source) const noexcept {
    const auto part = draw::pixel_region(at, source.size(), window_, 1);
    if (!part.is_empty()) {
        parent_.draw_pixels(at + part.pos + offset_,
                            part.size == source.size() ? source : source.subregion(part));
    }
}

template <typename Color>
void ClippedPainter::mask_with(base::PointI at, const draw::PixelSource& source, Color color,
                               int scale) const noexcept {
    if (!source.valid()) {
        return;
    }
    // An intact glyph stays a single blit, even when scaled.
    const Wide factor = scale < 1 ? 1 : scale;
    if (contains(window_, at, source.size().w * factor, source.size().h * factor)) {
        parent_.draw_pixels(at + offset_, source, color, static_cast<int>(factor));
    } else if (factor == 1) {
        const auto part = draw::pixel_region(at, source.size(), window_, 1);
        if (!part.is_empty()) {
            parent_.draw_pixels(at + part.pos + offset_, source.subregion(part), color, 1);
        }
    } else {
        // Cropping the source first would move the scale grid at a partial block.
        draw::for_each_mask_block(at, source, window_, scale, [&](base::RectI block) {
            parent_.fill({.pos = block.pos + offset_, .size = block.size}, color);
        });
    }
}

void ClippedPainter::draw_pixels(base::PointI at, const draw::PixelSource& source,
                                 canvas::ColorRole role, int scale) const noexcept {
    mask_with(at, source, role, scale);
}

void ClippedPainter::draw_pixels(base::PointI at, const draw::PixelSource& source, canvas::Ink ink,
                                 int scale) const noexcept {
    mask_with(at, source, ink, scale);
}

void ClippedPainter::draw_coverage(base::PointI at, const draw::CoverageBitmap& source,
                                   canvas::ColorRole role) const noexcept {
    const auto part = draw::pixel_region(at, source.size, window_, 1);
    if (part.is_empty() || source.pixels == nullptr) {
        return;
    }
    const auto* pixels =
        source.row(part.pos.y).subspan(static_cast<std::size_t>(part.pos.x)).data();
    const draw::CoverageBitmap view{
        .size = part.size,
        .pixels = pixels,
        .stride = source.stride,
    };
    parent_.draw_coverage(at + part.pos + offset_, view, role);
}

template <typename Color>
void ClippedPainter::rounded_with(base::RectI area, Color color,
                                  const CornerRadius& radius) const noexcept {
    const auto part = draw::pixel_region(area.pos, area.size, window_, 1);
    if (part.is_empty()) {
        return;
    }
    if (part.size == area.size) {
        parent_.fill_rounded({.pos = area.pos + offset_, .size = area.size}, color, radius);
        return;
    }
    // Compute corners on the full shape, not the clipped rectangle. Relative
    // rows keep even the exclusive right and bottom edges representable.
    const base::RectI shape{.pos = {}, .size = area.size};
    for (int row = part.pos.y; row < part.pos.y + part.size.h; ++row) {
        const auto span = base::intersect(rounded_row(shape, radius, row), part);
        if (!span.is_empty()) {
            parent_.fill({.pos = area.pos + span.pos + offset_, .size = span.size}, color);
        }
    }
}

void ClippedPainter::fill_rounded(base::RectI area, canvas::ColorRole role,
                                  const CornerRadius& radius) const noexcept {
    rounded_with(area, role, radius);
}

void ClippedPainter::fill_rounded(base::RectI area, canvas::Ink ink,
                                  const CornerRadius& radius) const noexcept {
    rounded_with(area, ink, radius);
}

} // namespace visor::ui
