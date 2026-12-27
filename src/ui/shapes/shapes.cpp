#include "visor/ui/shapes/shapes.hpp"

#include "visor/base/geometry/angle.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/shapes/rounded.hpp"
#include "visor/ui/style/theme.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <variant>

namespace visor::ui {
namespace {

using base::PointI;
using base::RectI;
using Wide = std::int64_t;
using Product = std::uint64_t;

// Keep ranges half-open and wide until the last intersection. This covers even
// the distance from INT_MIN to INT_MAX, including the latter pixel.
struct Range {
    Wide first = 0;
    Wide end = 0;

    constexpr Range() = default;
    constexpr Range(Wide begin, Wide limit) noexcept : first{begin}, end{limit} {}

    [[nodiscard]] Wide length() const noexcept { return end - first; }

    [[nodiscard]] Range within(Range other) const noexcept {
        return {std::max(first, other.first), std::min(end, other.end)};
    }
};

constexpr Wide kMax = std::numeric_limits<int>::max();
constexpr Range kAll{std::numeric_limits<int>::min(), kMax + 1};

// Never restart a pattern, rescale a curve or round an intersection at a strip
// boundary. Only the emitted rectangle and the iterated scanlines are clipped.
struct Raster {
    const Painter& painter;
    ShapeColor color;
    Range x = kAll;
    Range y = kAll;
    bool bounded = false;

    Raster(const Painter& target, ShapeColor paint) noexcept : painter{target}, color{paint} {
        if (const auto bounds = painter.visible_bounds()) {
            const auto [pos, size] = *bounds;
            x = kAll.within({pos.x, Wide{pos.x} + size.w});
            y = kAll.within({pos.y, Wide{pos.y} + size.h});
            bounded = true;
        }
    }

    [[nodiscard]] bool drawable(Range range) const noexcept {
        return range.length() > 0 && (bounded || range.length() <= kMaxUnclippedSteps);
    }

    void paint(Range columns, Range rows) const noexcept {
        columns = columns.within(x);
        rows = rows.within(y);
        if (!drawable(columns) || !drawable(rows)) {
            return;
        }
        const PointI pos{static_cast<int>(columns.first), static_cast<int>(rows.first)};
        std::visit(
            [&](auto ink) {
                if (columns.length() == 1 && rows.length() == 1) {
                    painter.plot(pos, ink);
                } else {
                    const int width = static_cast<int>(columns.length());
                    const int height = static_cast<int>(rows.length());
                    painter.fill({.pos = pos, .size = {.w = width, .h = height}}, ink);
                }
            },
            color);
    }

    void row(Range columns, Wide ordinate) const noexcept {
        paint(columns, {ordinate, ordinate + 1});
    }
};

template <typename Emit>
void subtract(Range outer, Range hole, Emit emit) noexcept {
    hole = outer.within(hole);
    if (hole.length() <= 0) {
        emit(outer);
    } else {
        emit(Range{outer.first, hole.first});
        emit(Range{hole.end, outer.end});
    }
}

struct Pattern {
    int period;
    int on;
};

Pattern pattern_for(Stroke stroke) noexcept {
    switch (stroke.style) {
        case LineStyle::Dotted:
            return {.period = 2 * stroke.width, .on = 1};
        case LineStyle::Dashed:
            return {.period = 5 * stroke.width, .on = 3 * stroke.width};
        case LineStyle::Solid:
            return {.period = 1, .on = 1};
    }
    return {.period = 1, .on = 1};
}

Wide distance(int a, int b) noexcept {
    return a < b ? Wide{b} - a : Wide{a} - b;
}

// Clip on the major axis before stepping. At step i of an n-step Bresenham
// walk the minor axis has advanced floor((i*m + (n-1)/2) / n) times. The
// unsigned product fits even for two full 32-bit differences. Only the first
// visible point requires division, and ties match walk_segment's strict tests.
int segment(const Raster& raster, PointI a, PointI b, Stroke stroke, int phase) noexcept {
    const bool steep = distance(a.y, b.y) > distance(a.x, b.x);
    if (steep) {
        std::swap(a.x, a.y);
        std::swap(b.x, b.y);
    }
    const Wide n = distance(b.x, a.x);
    const Wide m = distance(b.y, a.y);
    const int sx = a.x <= b.x ? 1 : -1;
    const int sy = a.y <= b.y ? 1 : -1;
    const int before = (stroke.width - 1) / 2;
    const int after = stroke.width / 2;
    const Range window = steep ? raster.y : raster.x;
    const Range available =
        sx > 0 ? Range{window.first - after - a.x, window.end + before - a.x}
               : Range{a.x - window.end - before + 1, a.x - window.first + after + 1};
    const Range steps = available.within({0, n + 1});
    const Pattern pattern = pattern_for(stroke);
    const int next = static_cast<int>((phase + n) % pattern.period);
    if (!raster.drawable(steps)) {
        return next;
    }
    const auto divisor = static_cast<Product>(std::max(Wide{1}, n));
    const Product initial =
        (static_cast<Product>(steps.first) * static_cast<Product>(m)) + ((divisor - 1) / 2);
    Wide minor = a.y + (sy * static_cast<Wide>(initial / divisor));
    Wide error = static_cast<Wide>(initial % divisor);
    int tick = static_cast<int>((phase + steps.first) % pattern.period);
    for (Wide i = steps.first; i < steps.end; ++i) {
        if (tick < pattern.on) {
            const Wide major = a.x + (sx * i);
            const Wide x = (steep ? minor : major) - before;
            const Wide y = (steep ? major : minor) - before;
            raster.paint({x, x + stroke.width}, {y, y + stroke.width});
        }
        if (++tick == pattern.period) {
            tick = 0;
        }
        error += m;
        if (error >= n) {
            minor += sy;
            error -= n;
        }
    }
    return next;
}

void path(const Raster& raster, std::span<const PointI> points, Stroke stroke,
          bool closed) noexcept {
    if (points.empty() || stroke.width < 1 || stroke.width > 255) {
        return;
    }
    int phase = 0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        phase = segment(raster, points[i - 1], points[i], stroke, phase);
    }
    if (points.size() == 1 || (closed && points.size() > 2)) {
        segment(raster, points.back(), points.front(), stroke, phase);
    }
}

// Compute a boundary x rounded toward +infinity. Only non-horizontal edges
// intersecting this scanline arrive here, ordered by increasing y. Magnitudes
// keep the full product exact on targets without a 128-bit integer type.
int crossing(PointI a, PointI b, Wide y) noexcept {
    const auto rows = static_cast<Product>(Wide{b.y} - a.y);
    const Product numerator =
        static_cast<Product>(y - a.y) * static_cast<Product>(distance(a.x, b.x));
    const Wide delta = a.x < b.x ? static_cast<Wide>((numerator + rows - 1) / rows)
                                 : -static_cast<Wide>(numerator / rows);
    return static_cast<int>(a.x + delta);
}

Range rounded_span(RectI area, const CornerRadius& corners, Wide y) noexcept {
    const auto span =
        rounded_row({.pos = {}, .size = area.size}, corners, static_cast<int>(y - area.pos.y));
    const Wide left = Wide{area.pos.x} + span.pos.x;
    return {left, left + span.size.w};
}

// Integer square root with a caller-supplied inclusive upper bound. The largest
// value squared here is INT_MAX, so signed 64-bit products are sufficient.
Wide root(Wide value, Wide upper) noexcept {
    Wide low = 0;
    while (low < upper) {
        const Wide mid = (low + upper + 1) / 2;
        if (mid * mid <= value) {
            low = mid;
        } else {
            upper = mid - 1;
        }
    }
    return low;
}

// The circle uses the half-pixel rim of a (2r+1)-pixel box. For integer
// offsets dx^2+dy^2 <= (r+1/2)^2 is exactly dx^2+dy^2 <= r*(r+1).
Range disc(Wide center, Wide dy, Wide radius) noexcept {
    if (dy < -radius || dy > radius) {
        return {};
    }
    const Wide dx = root((radius * (radius + 1)) - (dy * dy), radius);
    return {center - dx, center + dx + 1};
}

Range ellipse_span(RectI area, Wide y, Wide inset) noexcept {
    const Wide w = area.size.w - (2 * inset);
    const Wide h = area.size.h - (2 * inset);
    const Wide row = y - area.pos.y - inset;
    if (w <= 0 || row < 0 || row >= h) {
        return {};
    }
    const Wide left = area.pos.x + inset;
    if (w == h && w % 2 != 0) {
        return disc(left + (w / 2), row - (h / 2), h / 2);
    }
    // In doubled pixel-centre coordinates, dx^2 <= w^2*(h^2-dy^2)/h^2.
    // A normal display needs only log2(w) iterations. On enormous boxes
    // normalize first so the product of four dimensions cannot overflow.
    const Wide dy = (2 * row) + 1 - h;
    Wide span = 0;
    if (w * h <= kMax) {
        span = root(w * w * ((h * h) - (dy * dy)) / (h * h), w);
    } else {
        const Wide normalized = dy * kMax / h;
        span = w * root((kMax * kMax) - (normalized * normalized), kMax) / kMax;
    }
    const Wide gap = (w - span) / 2;
    return {left + gap, left + w - gap};
}

void ellipse(const Raster& raster, RectI area, int width) noexcept {
    const Range rows = raster.y.within({area.pos.y, Wide{area.pos.y} + area.size.h});
    if (area.is_empty() || width < 1 || !raster.drawable(rows)) {
        return;
    }
    for (Wide y = rows.first; y < rows.end; ++y) {
        subtract(ellipse_span(area, y, 0), ellipse_span(area, y, width),
                 [&](Range span) { raster.row(span, y); });
    }
}

// Half-plane sin(a) * (x-cx) <= cos(a) * (y-cy). One division gives the
// inclusive ray boundary on this row, even when the ray wraps past zero.
Range half_plane(PointI direction, Wide cx, Wide dy) noexcept {
    const Wide right = direction.x * dy;
    const int scale = direction.y;
    if (scale == 0) {
        return right >= 0 ? kAll : Range{};
    }
    const Wide magnitude = scale < 0 ? -scale : scale;
    const Wide limit = right >= 0 ? right / magnitude : (right - magnitude + 1) / magnitude;
    return scale > 0 ? Range{kAll.first, cx + limit + 1} : Range{cx - limit, kAll.end};
}

PointI ray(int angle) noexcept {
    return {base::sine_degrees(angle + 90), base::sine_degrees(angle)};
}

void circular(const Raster& raster, PointI center, int radius, int start, int sweep,
              Wide width) noexcept {
    if (radius < 0 || width <= 0 || sweep == 0) {
        return;
    }
    const Range rows = raster.y.within({Wide{center.y} - radius, Wide{center.y} + radius + 1});
    if (!raster.drawable(rows)) {
        return;
    }
    start %= 360;
    sweep = std::clamp(sweep, -360, 360);
    if (sweep < 0) {
        start += sweep;
        sweep = -sweep;
    }
    const auto first = sweep == 360 ? PointI{} : ray(start);
    const auto last = sweep == 360 ? PointI{} : -ray(start + sweep);
    for (Wide y = rows.first; y < rows.end; ++y) {
        const Wide dy = y - center.y;
        const Range outer = disc(center.x, dy, radius);
        const Range inner = disc(center.x, dy, Wide{radius} - width);
        const auto paint = [&](Range span) {
            subtract(span, inner, [&](Range part) { raster.row(part, y); });
        };
        if (sweep == 360) {
            paint(outer);
            continue;
        }
        const Range a = outer.within(half_plane(first, center.x, dy));
        const Range b = outer.within(half_plane(last, center.x, dy));
        if (sweep <= 180) {
            paint(a.within(b));
        } else {
            paint(a);
            subtract(b, a, paint);
        }
    }
}

} // namespace

void draw_line(const Painter& painter, PointI from, PointI to, ShapeColor color,
               Stroke stroke) noexcept {
    const std::array points{from, to};
    draw_polyline(painter, points, color, stroke);
}

void draw_polyline(const Painter& painter, std::span<const PointI> points, ShapeColor color,
                   Stroke stroke) noexcept {
    path({painter, color}, points, stroke, false);
}

void draw_polygon(const Painter& painter, std::span<const PointI> points, ShapeColor color,
                  Stroke stroke) noexcept {
    path({painter, color}, points, stroke, true);
}

void draw_triangle(const Painter& painter, PointI a, PointI b, PointI c, ShapeColor color,
                   Stroke stroke) noexcept {
    const std::array points{a, b, c};
    draw_polygon(painter, points, color, stroke);
}

void fill_triangle(const Painter& painter, PointI a, PointI b, PointI c,
                   ShapeColor color) noexcept {
    const std::array points{a, b, c};
    fill_polygon(painter, points, color);
}

void fill_polygon(const Painter& painter, std::span<const PointI> points,
                  ShapeColor color) noexcept {
    if (points.size() < 3 || points.size() > kMaxPolygonVertices) {
        return;
    }
    const Raster raster{painter, color};
    const auto [low, high] = std::ranges::minmax_element(points, {}, &PointI::y);
    const Range rows = raster.y.within({low->y, high->y});
    if (!raster.drawable(rows)) {
        return;
    }
    std::array<int, kMaxPolygonVertices> crossings{};
    for (Wide y = rows.first; y < rows.end; ++y) {
        std::size_t count = 0;
        PointI previous = points.back();
        for (const auto point : points) {
            if (previous.y <= y && y < point.y) {
                crossings[count++] = crossing(previous, point, y);
            } else if (point.y <= y && y < previous.y) {
                crossings[count++] = crossing(point, previous, y);
            }
            previous = point;
        }
        auto const active = std::span{crossings}.first(count);
        std::ranges::sort(active);
        for (std::size_t i = 1; i < count; i += 2) {
            raster.row({active[i - 1], active[i]}, y);
        }
    }
}

void draw_rect(const Painter& painter, RectI area, ShapeColor color, int width) noexcept {
    if (width < 1 || area.is_empty()) {
        return;
    }
    const Raster raster{painter, color};
    const Range columns{area.pos.x, Wide{area.pos.x} + area.size.w};
    const Range rows{area.pos.y, Wide{area.pos.y} + area.size.h};
    if (std::min(area.size.w, area.size.h) <= 2 * Wide{width}) {
        raster.paint(columns, rows);
        return;
    }
    const Range middle{rows.first + width, rows.end - width};
    raster.paint(columns, {rows.first, middle.first});
    raster.paint(columns, {middle.end, rows.end});
    raster.paint({columns.first, columns.first + width}, middle);
    raster.paint({columns.end - width, columns.end}, middle);
}

void draw_rounded_rect(const Painter& painter, RectI area, ShapeColor color,
                       const CornerRadius& corners, int width) noexcept {
    if (corners == CornerRadius{}) {
        draw_rect(painter, area, color, width);
        return;
    }
    const Raster raster{painter, color};
    const Range rows = raster.y.within({area.pos.y, Wide{area.pos.y} + area.size.h});
    if (width <= 0 || area.is_empty() || !raster.drawable(rows)) {
        return;
    }
    const int inset = std::min({width, area.size.w, area.size.h});
    const auto reduce = [inset](int r) {
        return static_cast<std::uint8_t>(std::max(0, r - inset));
    };
    const CornerRadius reduced{
        .top_left = reduce(corners.top_left),
        .top_right = reduce(corners.top_right),
        .bottom_right = reduce(corners.bottom_right),
        .bottom_left = reduce(corners.bottom_left),
    };
    const RectI inner{
        .pos = {},
        .size = {.w = area.size.w - inset - inset, .h = area.size.h - inset - inset},
    };
    for (Wide y = rows.first; y < rows.end; ++y) {
        const Range outer = rounded_span(area, corners, y);
        const auto hole = rounded_span(inner, reduced, y - area.pos.y - inset);
        const Wide left = Wide{area.pos.x} + inset;
        subtract(outer, {left + hole.first, left + hole.end},
                 [&](Range span) { raster.row(span, y); });
    }
}

void draw_ellipse(const Painter& painter, RectI area, ShapeColor color, int width) noexcept {
    ellipse({painter, color}, area, width);
}

void fill_ellipse(const Painter& painter, RectI area, ShapeColor color) noexcept {
    ellipse({painter, color}, area, std::numeric_limits<int>::max());
}

void draw_circle(const Painter& painter, PointI center, int radius, ShapeColor color,
                 int width) noexcept {
    draw_arc(painter, center, radius, 0, 360, color, width);
}

void fill_circle(const Painter& painter, PointI center, int radius, ShapeColor color) noexcept {
    fill_sector(painter, center, radius, 0, 360, color);
}

void draw_arc(const Painter& painter, PointI center, int radius, int start_degrees,
              int sweep_degrees, ShapeColor color, int width) noexcept {
    circular({painter, color}, center, radius, start_degrees, sweep_degrees, width);
}

void fill_sector(const Painter& painter, PointI center, int radius, int start_degrees,
                 int sweep_degrees, ShapeColor color) noexcept {
    circular({painter, color}, center, radius, start_degrees, sweep_degrees, Wide{radius} + 1);
}

} // namespace visor::ui
