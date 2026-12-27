#include "testing.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/bindings/display.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/clipped_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/style/theme.hpp"

#include <array>
#include <cstdint>
#include <limits>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::Canvas;
using visor::canvas::ColorRole;
using visor::canvas::Ink;
using visor::canvas::Mono1Traits;
using visor::canvas::Rgb565Traits;
using visor::canvas::Xrgb8888Traits;
using visor::draw::CoverageBitmap;
using visor::draw::PixelSource;
using visor::host::PixelFormat;
using visor::ui::CanvasPainter;
using visor::ui::ClippedPainter;
using visor::ui::CornerRadius;
using visor::ui::kColorTheme;
using visor::ui::Painter;

// The reference is an ordinary full-frame paint, cropped only when reading it
// back. The nested views instead paint into a strip with a nonzero scene origin.
template <typename Format = Xrgb8888Traits, typename Paint>
void compare_with_crop(Paint paint) {
    constexpr RectI strip{.pos = {2, 4}, .size = {.w = 19, .h = 10}};
    constexpr RectI crop{.pos = {5, 6}, .size = {.w = 14, .h = 8}};
    constexpr auto ground = Format::from_ink(Ink::from_rgb(0x144663));
    Canvas<SizeI{.w = 23, .h = 17}, Format> reference;
    Canvas<strip.size, Format> actual;
    reference.fill(ground);
    actual.fill(ground);
    const CanvasPainter full{reference, kColorTheme};
    const CanvasPainter parent{actual, strip, kColorTheme};
    const ClippedPainter outer{parent, {.pos = {5, 2}, .size = {.w = 17, .h = 13}}, {8, 3}};
    const ClippedPainter inner{outer, {.pos = {-5, 3}, .size = {.w = 16, .h = 9}}, {-6, 4}};
    VISOR_CHECK_EQ(outer.visible_bounds(), (RectI{.pos = {-3, 1}, .size = {.w = 16, .h = 10}}));
    VISOR_CHECK_EQ(inner.visible_bounds(), (RectI{.pos = {3, -1}, .size = crop.size}));
    paint(full, PointI{2, 7});
    paint(inner, PointI{});
    for (int y = 0; y < strip.size.h; ++y) {
        for (int x = 0; x < strip.size.w; ++x) {
            const auto at = strip.pos + PointI{x, y};
            VISOR_CHECK_EQ(actual.get({x, y}), crop.contains(at) ? reference.get(at) : ground);
        }
    }
}

void clips_original_geometry() {
    compare_with_crop([](const Painter& painter, PointI origin) {
        painter.fill({.pos = origin - PointI{1, 2}, .size = {.w = 8, .h = 14}}, ColorRole::Muted);
        painter.fill({.pos = origin + PointI{7, 2}, .size = {.w = 12, .h = 2}}, Ink::black());
        painter.plot(origin + PointI{3, -1}, Ink::white());
        painter.plot(origin + PointI{16, 6}, ColorRole::Border);
        painter.plot(origin + PointI{17, 6}, Ink::white());
        painter.plot(origin + PointI{16, 7}, ColorRole::Border);
    });
    compare_with_crop([](const Painter& painter, PointI origin) {
        constexpr CornerRadius radii{
            .top_left = 255,
            .top_right = 2,
            .bottom_right = 4,
            .bottom_left = 1,
        };
        painter.fill_rounded({.pos = origin + PointI{1, -2}, .size = {.w = 16, .h = 9}},
                             ColorRole::Accent, radii);
        painter.fill_rounded({.pos = origin + PointI{10, 1}, .size = {.w = 9, .h = 8}},
                             Ink::black(), radii);
        painter.fill_rounded({.pos = origin + PointI{5, 1}, .size = {.w = 5, .h = 5}}, Ink::white(),
                             radii);
    });
}

// Every row has padding. The first crop starts between bits, then the two
// painter clips cut away additional columns and the top of the first block.
constexpr std::array<std::uint8_t, 12> kRows{
    0xd3, 0x48, 0xff, 0xa8, 0x22, 0xff, 0x56, 0x14, 0xff, 0x81, 0x92, 0xff,
};
constexpr auto kSource = PixelSource{PixelFormat::Mono1, {.w = 15, .h = 4}, kRows, 3}.subregion(
    {.pos = {1, 0}, .size = {.w = 13, .h = 4}});

void clips_colors_and_masks() {
    compare_with_crop<Mono1Traits>([](const Painter& painter, PointI origin) {
        painter.draw_pixels(origin - PointI{0, 2}, kSource);
    });
    compare_with_crop([](const Painter& painter, PointI origin) {
        painter.draw_pixels(origin - PointI{0, 2}, kSource, ColorRole::Disabled, 0);
        painter.draw_pixels(origin + PointI{1, 4}, kSource, Ink::black(), 1);
    });
    compare_with_crop<Rgb565Traits>([](const Painter& painter, PointI origin) {
        painter.draw_pixels(origin + PointI{1, -2}, kSource, Ink::from_rgb(0xd55072), 3);
    });
    compare_with_crop([](const Painter& painter, PointI origin) {
        painter.draw_pixels(origin - PointI{8, 3}, kSource, ColorRole::Accent, 3);
    });
    compare_with_crop([](const Painter& painter, PointI origin) {
        const auto glyph = kSource.subregion({.pos = {2, 1}, .size = {.w = 5, .h = 3}});
        painter.draw_pixels(origin + PointI{4, 0}, glyph, ColorRole::Foreground, 2);
    });
    compare_with_crop([](const Painter& painter, PointI origin) {
        constexpr std::array<std::uint8_t, 14> colors{
            0x00, 0xf8, 0xe0, 0x07, 0x1f, 0x00, 0xcc, 0xff, 0xff, 0x00, 0x00, 0x00, 0xf8, 0xcc,
        };
        const PixelSource rgb{PixelFormat::RGB565, {.w = 3, .h = 2}, colors, 7};
        painter.draw_pixels(origin + PointI{2, -1}, rgb);
        painter.draw_pixels(origin + PointI{12, 2}, rgb, ColorRole::Accent, 2);
    });
}

void preserves_coverage() {
    const auto paint = [](const Painter& painter, PointI origin) {
        constexpr std::array<std::uint8_t, 18> samples{
            0, 32, 64, 200, 255, 0, 0, 127, 128, 255, 64, 0, 255, 0, 96, 192, 32, 0,
        };
        const CoverageBitmap mask{
            .size = {.w = 5, .h = 3},
            .pixels = samples.data() + 12,
            .stride = -6,
        };
        painter.draw_coverage(origin + PointI{1, -2}, mask, ColorRole::Accent);
    };
    compare_with_crop<Rgb565Traits>(paint);
    compare_with_crop<Xrgb8888Traits>(paint);
}

void respects_coordinate_limits() {
    constexpr int high = std::numeric_limits<int>::max();
    constexpr int low = std::numeric_limits<int>::min();
    constexpr RectI clip{.pos = {}, .size = {.w = 4, .h = 3}};
    Canvas<clip.size> canvas;
    const CanvasPainter parent{canvas};
    const ClippedPainter hidden{parent, clip, {low, low}};
    VISOR_CHECK_EQ(hidden.visible_bounds(), RectI{});
    hidden.plot({low, low}, Ink::white());
    VISOR_CHECK(!canvas.get({0, 0}));

    // Only the top-left 2x2 square has representable local coordinates.
    const ClippedPainter edge{parent, clip, {1 - high, 1 - high}};
    constexpr PointI start{high - 1, high - 1};
    VISOR_CHECK_EQ(edge.visible_bounds(), (RectI{.pos = start, .size = {.w = 2, .h = 2}}));
    edge.fill({.pos = start, .size = {.w = high, .h = high}}, Ink::white());
    VISOR_CHECK(canvas.get({0, 0}));
    VISOR_CHECK(canvas.get({1, 1}));
    edge.plot({high, high}, ColorRole::Background);
    VISOR_CHECK(!canvas.get({1, 1}));
    VISOR_CHECK(!canvas.get({2, 1}));
    VISOR_CHECK(!canvas.get({1, 2}));

    constexpr std::array<std::uint8_t, 3> center{0x00, 0x40, 0x00};
    const PixelSource mask{PixelFormat::Mono1, {.w = 3, .h = 3}, center, 1};
    const ClippedPainter view{parent, {.pos = {1, 1}, .size = {.w = 2, .h = 1}}};
    view.draw_pixels({low, low}, mask, ColorRole::Foreground, high);
    VISOR_CHECK(canvas.get({1, 1}));
    VISOR_CHECK(canvas.get({2, 1}));
    VISOR_CHECK(!canvas.get({3, 1}));
    VISOR_CHECK(!canvas.get({2, 2}));
}

} // namespace

// NOLINTNEXTLINE(misc-use-internal-linkage) -- registry entry, called from main.cpp.
void run_clip_tests() {
    clips_original_geometry();
    clips_colors_and_masks();
    preserves_coverage();
    respects_coordinate_limits();
}
