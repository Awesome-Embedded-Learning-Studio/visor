#include "testing.hpp"

#include "visor/base/geometry/angle.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/shapes/rounded.hpp"
#include "visor/ui/shapes/shapes.hpp"
#include "visor/ui/shapes/stroke.hpp"
#include "visor/ui/style/theme.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::Canvas;
using visor::canvas::ColorRole;
using visor::canvas::Ink;
using visor::ui::CanvasPainter;
using visor::ui::CornerRadius;
using visor::ui::LineStyle;
using visor::ui::Painter;

constexpr auto kOn = ColorRole::Foreground;
constexpr int kLow = std::numeric_limits<int>::min();
constexpr int kHigh = std::numeric_limits<int>::max();
constexpr SizeI kSquare{.w = 19, .h = 19};
constexpr CornerRadius kCorners{.top_left = 4, .top_right = 255, .bottom_left = 2};

constexpr RectI box(int x, int y, int width, int height) {
    return {.pos = {x, y}, .size = {.w = width, .h = height}};
}

static_assert(visor::base::sine_degrees(-90) == -visor::base::kSineScale);
static_assert(visor::base::sine_degrees(450) == visor::base::kSineScale);
static_assert(visor::ui::rounded_row(box(3, 2, 16, 10), kCorners, 0) == box(7, 2, 7, 1));
static_assert(visor::ui::rounded_row(box(3, 2, 16, 10), kCorners, 9) == box(5, 11, 14, 1));
static_assert(visor::ui::rounded_row(box(kHigh, 1, 1, 2), kCorners, 0).is_empty());

void segment_matches_bresenham_in_every_octant() {
    // Compare the clipped fast-forward with the old four plots at every step.
    constexpr PointI origin{9, 9};
    for (int y = -5; y < 24; ++y) {
        for (int x = -5; x < 24; ++x) {
            Canvas<kSquare> expected;
            Canvas<kSquare> actual;
            const CanvasPainter reference{expected};
            const CanvasPainter clipped{actual};
            visor::ui::walk_segment({x, y}, origin, [&reference](PointI at) {
                reference.plot(at, kOn);
                reference.plot({at.x + 1, at.y}, kOn);
                reference.plot({at.x, at.y + 1}, kOn);
                reference.plot({at.x + 1, at.y + 1}, kOn);
            });
            paint_segment(clipped, {x, y}, origin, kOn);
            VISOR_CHECK(std::ranges::equal(actual.pixels(), expected.pixels()));
        }
    }
}

void path_phase_and_width() {
    Canvas<kSquare> canvas;
    const CanvasPainter painter{canvas};
    constexpr std::array trace{PointI{-4, 1}, PointI{3, 1}, PointI{3, 10}};
    draw_polyline(painter, trace, kOn, {.style = LineStyle::Dashed});
    for (int x = 0; x <= 3; ++x) {
        VISOR_CHECK(canvas.get({x, 1}) == ((x + 4) % 5 < 3));
    }
    for (int y = 1; y <= 10; ++y) {
        VISOR_CHECK(canvas.get({3, y}) == ((y + 6) % 5 < 3));
    }
    draw_line(painter, {1, 14}, {17, 14}, Ink::white(), {.width = 2, .style = LineStyle::Dotted});
    for (int x = 1; x < 19; ++x) {
        VISOR_CHECK(canvas.get({x, 15}) == ((x - 1) % 4 < 2));
    }
    draw_line(painter, {9, 5}, {9, 5}, kOn, {.width = 3});
    VISOR_CHECK(canvas.get({8, 4}));
    VISOR_CHECK(canvas.get({10, 6}));
    VISOR_CHECK(!canvas.get({11, 6}));
}

void frames_never_erase_the_interior() {
    Canvas<kSquare> canvas;
    const CanvasPainter painter{canvas};
    painter.plot({9, 9}, kOn);
    draw_rounded_rect(painter, box(1, 1, 16, 14), kOn, kCorners, 2);
    VISOR_CHECK(!canvas.get({1, 1}));
    VISOR_CHECK(canvas.get({5, 1}));
    VISOR_CHECK(canvas.get({9, 9}));
    VISOR_CHECK(!canvas.get({9, 10}));
    VISOR_CHECK(canvas.get({16, 14}));
    VISOR_CHECK(canvas.get({15, 13}));
    VISOR_CHECK(!canvas.get({14, 12}));
    draw_rect(painter, box(5, 5, 7, 7), kOn);
    VISOR_CHECK(canvas.get({5, 8}));
    VISOR_CHECK(canvas.get({11, 9}));
    VISOR_CHECK(!canvas.get({12, 9}));
    VISOR_CHECK(canvas.get({9, 9}));
    VISOR_CHECK(!canvas.get({9, 10}));
    canvas.set_clear(false);
    draw_rect(painter, box(2, 2, 3, 5), kOn, kHigh);
    VISOR_CHECK(canvas.get({3, 4}));
    VISOR_CHECK(!canvas.get({5, 4}));
}

void discs_arcs_and_sectors() {
    Canvas<kSquare> canvas;
    const CanvasPainter painter{canvas};
    constexpr PointI center{9, 9};
    draw_arc(painter, center, 6, 0, 90, kOn, 2);
    VISOR_CHECK(canvas.get({15, 9}));
    VISOR_CHECK(canvas.get({9, 15}));
    VISOR_CHECK(canvas.get({14, 9}));
    VISOR_CHECK(!canvas.get({9, 3}));
    VISOR_CHECK(!canvas.get({3, 9}));
    VISOR_CHECK(!canvas.get(center));
    canvas.set_clear(false);
    fill_sector(painter, center, 6, 360, -90, kOn);
    VISOR_CHECK(canvas.get(center));
    VISOR_CHECK(canvas.get({12, 6}));
    VISOR_CHECK(!canvas.get({12, 12}));
    VISOR_CHECK(canvas.get({15, 9}));
    VISOR_CHECK(canvas.get({9, 3}));
    VISOR_CHECK(!canvas.get({8, 3}));
    canvas.set_clear(false);
    fill_sector(painter, center, 6, -45, 270, kOn);
    VISOR_CHECK(canvas.get({12, 6}));
    VISOR_CHECK(canvas.get({6, 6}));
    VISOR_CHECK(!canvas.get({9, 6}));
    VISOR_CHECK(canvas.get({8, 12}));
    VISOR_CHECK(canvas.get(center));
    canvas.set_clear(false);
    draw_circle(painter, center, 5, kOn);
    VISOR_CHECK(!canvas.get(center));
    VISOR_CHECK(canvas.get({4, 9}));
    VISOR_CHECK(!canvas.get({3, 9}));
    fill_sector(painter, center, 5, kHigh, kLow, kOn);
    Canvas<kSquare> disc;
    fill_circle(CanvasPainter{disc}, center, 5, kOn);
    VISOR_CHECK(std::ranges::equal(disc.pixels(), canvas.pixels()));
    Canvas<kSquare> ellipse;
    fill_ellipse(CanvasPainter{ellipse}, box(4, 4, 11, 11), kOn);
    VISOR_CHECK(std::ranges::equal(disc.pixels(), ellipse.pixels()));
    canvas.set_clear(false);
    draw_ellipse(painter, box(2, 4, 14, 9), kOn, 2);
    VISOR_CHECK(canvas.get({2, 8}));
    VISOR_CHECK(canvas.get({15, 8}));
    VISOR_CHECK(canvas.get({8, 4}));
    VISOR_CHECK(!canvas.get({2, 4}));
    VISOR_CHECK(!canvas.get({8, 8}));
    VISOR_CHECK(!canvas.get({16, 8}));
}

void even_odd_fill_and_shared_diagonal() {
    Canvas<kSquare> canvas;
    const CanvasPainter painter{canvas};
    constexpr std::array concave{
        PointI{2, 2},  PointI{14, 2}, PointI{14, 13}, PointI{11, 13},
        PointI{11, 5}, PointI{6, 5},  PointI{6, 13},  PointI{2, 13},
    };
    fill_polygon(painter, concave, kOn);
    VISOR_CHECK(canvas.get({2, 2}));
    VISOR_CHECK(!canvas.get({14, 2}));
    VISOR_CHECK(!canvas.get({2, 13}));
    VISOR_CHECK(canvas.get({4, 11}));
    VISOR_CHECK(!canvas.get({8, 11}));
    VISOR_CHECK(canvas.get({11, 11}));
    VISOR_CHECK(canvas.get({8, 4}));
    VISOR_CHECK(!canvas.get({8, 5}));
    canvas.set_clear(false);
    constexpr PointI a{2, 2};
    constexpr PointI b{15, 2};
    constexpr PointI c{15, 12};
    constexpr PointI d{2, 12};
    fill_triangle(painter, a, b, c, kOn);
    Canvas<kSquare> other;
    fill_triangle(CanvasPainter{other}, a, d, c, kOn);
    for (int y = 0; y < 19; ++y) {
        for (int x = 0; x < 19; ++x) {
            const PointI point{x, y};
            const int count =
                static_cast<int>(canvas.get(point)) + static_cast<int>(other.get(point));
            VISOR_CHECK(count == static_cast<int>(box(2, 2, 13, 10).contains(point)));
        }
    }
}

void degeneracies_and_extreme_coordinates() {
    Canvas<kSquare> canvas;
    const CanvasPainter painter{canvas};
    bool invoked = false;
    visor::ui::walk_segment({kLow, 2}, {kHigh, 2}, [&](PointI) { invoked = true; });
    VISOR_CHECK(!invoked);
    std::array<PointI, visor::ui::kMaxPolygonVertices + 1> excessive{};
    excessive[1] = {12, 12};
    excessive[2] = {0, 12};
    fill_polygon(painter, excessive, kOn);
    fill_polygon(painter, {}, kOn);
    fill_triangle(painter, {0, 0}, {8, 8}, {3, 3}, kOn);
    draw_polyline(painter, {}, kOn);
    draw_line(painter, {1, 1}, {5, 1}, kOn, {.width = 0});
    draw_line(painter, {1, 1}, {5, 1}, kOn, {.width = kHigh});
    draw_arc(painter, {9, 9}, 7, kLow, 0, kOn);
    draw_circle(painter, {9, 9}, -1, kOn);
    draw_rect(painter, box(3, 3, 3, 3), kOn, -1);
    fill_ellipse(painter, box(0, kLow, kHigh, kHigh), kOn);
    draw_ellipse(painter, box(0, 0, 0, 9), kOn);
    draw_rounded_rect(painter, box(kHigh, kHigh, kHigh, kHigh), kOn, kCorners);
    VISOR_CHECK(std::ranges::all_of(canvas.pixels(), [](auto byte) { return byte == 0; }));
    draw_circle(painter, {3, 3}, 0, kOn);
    VISOR_CHECK(canvas.get({3, 3}));
    VISOR_CHECK(!canvas.get({4, 3}));
    constexpr std::array one_point{PointI{2, 9}};
    draw_polygon(painter, one_point, kOn);
    VISOR_CHECK(canvas.get({2, 9}));
    draw_line(painter, {kLow, kLow}, {kHigh, kHigh}, kOn);
    draw_line(painter, {9, kHigh}, {9, kLow}, kOn);
    VISOR_CHECK(canvas.get({0, 0}));
    VISOR_CHECK(canvas.get({18, 18}));
    VISOR_CHECK(!canvas.get({17, 18}));
    VISOR_CHECK(canvas.get({9, 0}));
    VISOR_CHECK(canvas.get({9, 18}));
    canvas.set_clear(false);
    fill_triangle(painter, {kLow, kLow}, {kHigh, kHigh}, {kLow, kHigh}, kOn);
    VISOR_CHECK(canvas.get({0, 1}));
    VISOR_CHECK(!canvas.get({1, 0}));
    VISOR_CHECK(!canvas.get({4, 4}));
    fill_circle(painter, {9, 9}, kHigh, kOn);
    VISOR_CHECK(canvas.get({9, 9}));
    VISOR_CHECK(canvas.get({18, 0}));
}

void paint_scene(const Painter& painter) {
    constexpr auto ink = Ink::from_rgb(0x2d8c72);
    constexpr auto accent = ColorRole::Accent;
    constexpr std::array points{PointI{2, 3}, PointI{22, 1}, PointI{10, 15}, PointI{4, 7}};
    fill_polygon(painter, points, accent);
    draw_polygon(painter, points, ink, {.style = LineStyle::Dotted});
    draw_circle(painter, {16, 22}, 7, accent, 2);
    fill_ellipse(painter, box(20, 17, 14, 6), ink);
    draw_ellipse(painter, box(18, 15, 18, 10), kOn);
    draw_triangle(painter, {37, 4}, {43, 17}, {24, 6}, ink);
    draw_arc(painter, {38, 24}, 8, 310, 133, kOn, 2);
    fill_sector(painter, {1, 23}, 8, -72, 202, ink);
    draw_rounded_rect(painter, box(3, 28, 40, 10), accent, kCorners, 2);
    draw_line(painter, {18, 44}, {6, -4}, ink, {.width = 2, .style = LineStyle::Dashed});
    draw_line(painter, {kLow, 0}, {kHigh, 0}, ink, {.style = LineStyle::Dotted});
    draw_rect(painter, box(26, 27, 6, 7), accent);
}

template <typename Traits>
void replay_strips() {
    Canvas<SizeI{.w = 47, .h = 37}, Traits> full;
    paint_scene(CanvasPainter{full, visor::ui::kColorTheme});
    VISOR_CHECK(full.get({0, 0}) == Traits::from_ink(Ink::from_rgb(0x2d8c72)));
    VISOR_CHECK(full.get({31, 31}) == Traits::from_ink(visor::ui::kColorTheme.accent));
    for (int top = 0; top < 37; top += 6) {
        Canvas<SizeI{.w = 47, .h = 6}, Traits> strip;
        const int rows = std::min(6, 37 - top);
        paint_scene(CanvasPainter{strip, box(0, top, 47, rows), visor::ui::kColorTheme});
        for (int y = 0; y < 6; ++y) {
            for (int x = 0; x < 47; ++x) {
                VISOR_CHECK(strip.get({x, y}) == full.get({x, top + y}));
            }
        }
    }
}

} // namespace

// NOLINTNEXTLINE(misc-use-internal-linkage) -- registry entry, called from main.cpp.
void run_shape_tests() {
    segment_matches_bresenham_in_every_octant();
    path_phase_and_width();
    frames_never_erase_the_interior();
    discs_arcs_and_sectors();
    even_odd_fill_and_shared_diagonal();
    degeneracies_and_extreme_coordinates();
    replay_strips<visor::canvas::Mono1Traits>();
    replay_strips<visor::canvas::Rgb565Traits>();
    replay_strips<visor::canvas::Xrgb8888Traits>();
}
