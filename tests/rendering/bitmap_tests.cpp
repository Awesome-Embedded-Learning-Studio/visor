#include "testing.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/bindings/display.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/mono_bitmap.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/canvas_painter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::Canvas;
using visor::canvas::ColorRole;
using visor::canvas::Ink;
using visor::canvas::Rgb565Traits;
using visor::canvas::Xrgb8888Traits;
using visor::draw::MonoBitmap;
using visor::draw::PixelSource;
using visor::host::PixelFormat;
using visor::ui::CanvasPainter;

// Hand-written in the exact shape visor.fontgen emits (B7's sample image, the
// 11x5 chevron): same member names, same packing, same comments. The
// assembly exercised here is the assembly a generated header goes through.
namespace assets::chevron {
inline constexpr std::size_t kWidth = 11;
inline constexpr std::size_t kHeight = 5;
inline constexpr std::size_t kStrideBytes = 2;
// Verbatim fontgen output shape: the generated header emits a plain array,
// and this case exercises that exact shape.
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
inline constexpr std::uint8_t kBits[] = {
    0xf8, 0x00, // row 0
    0x04, 0x00, // row 1
    0x02, 0x00, // row 2
    0x01, 0xe0, // row 3
    0x00, 0x00, // row 4
};
} // namespace assets::chevron

// A generated header is a view's storage: the members line up without any
// repacking, and the emitted kStrideBytes must equal the derived one.
constexpr MonoBitmap kChevronBitmap{
    .width = assets::chevron::kWidth,
    .height = assets::chevron::kHeight,
    .rows = assets::chevron::kBits,
};
constexpr PixelSource kChevron{kChevronBitmap};
static_assert(assets::chevron::kStrideBytes == kChevronBitmap.stride());
static_assert(kChevronBitmap.pixel(0, 0));
static_assert(!kChevronBitmap.pixel(10, 0));
static_assert(kChevronBitmap.pixel(8, 3));
static_assert(!kChevronBitmap.pixel(11, 0));
static_assert(assets::chevron::kStrideBytes == kChevron.stride_bytes());
static_assert(kChevron.mask({0, 0}));   // row 0's first lit pixel, MSB side
static_assert(!kChevron.mask({10, 0})); // row 0's last pixel is padding-dark
static_assert(kChevron.mask({8, 3}));   // row 3, second byte's first pixel
static_assert(!kChevron.mask({11, 0})); // out of range reads as dark

// 8x8 diagonal, one lit pixel per row: the classic walking-bit pattern. The
// row array is a named constant the view points at — a view over a temporary
// would dangle before main even starts.
constexpr std::array<std::uint8_t, 8> kDiagonalRows{0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};
constexpr PixelSource kDiagonal{PixelFormat::Mono1, {.w = 8, .h = 8}, kDiagonalRows, 1};

void rejects_incomplete_or_impossible_sources() {
    constexpr auto maximum = std::numeric_limits<std::size_t>::max();
    constexpr auto huge = std::numeric_limits<int>::max();
    constexpr SizeI square{.w = 2, .h = 2};
    constexpr auto mono = PixelFormat::Mono1;
    constexpr std::array invalid{
        PixelSource{},
        PixelSource{mono, square, {}, 1},
        PixelSource{mono, square, kDiagonalRows, 0},
        PixelSource{mono, {.w = 0, .h = 1}, kDiagonalRows, 1},
        PixelSource{mono, {.w = 1, .h = -1}, kDiagonalRows, 1},
        PixelSource{mono, {.w = 9, .h = 1}, kDiagonalRows, 1},
        PixelSource{mono, square, kDiagonalRows, maximum},
        PixelSource{static_cast<PixelFormat>(255), square, kDiagonalRows, 1},
        PixelSource{PixelFormat::RGB565, square, kDiagonalRows, 3},
        PixelSource{PixelFormat::RGB565, square, kDiagonalRows, 5},
        PixelSource{PixelFormat::XRGB8888, square, kDiagonalRows, 8},
        PixelSource{PixelFormat::XRGB8888, {.w = huge, .h = huge}, kDiagonalRows, maximum},
        PixelSource{MonoBitmap{.width = maximum, .height = 1, .rows = kDiagonalRows}},
        PixelSource{MonoBitmap{.width = 9, .height = 5, .rows = kDiagonalRows}},
    };
    Canvas<square, Xrgb8888Traits> canvas;
    constexpr auto initial = 0xff112233U;
    canvas.fill(initial);
    const CanvasPainter painter{canvas};
    for (const auto& source : invalid) {
        VISOR_CHECK(!source.valid());
        VISOR_CHECK_EQ(source.size(), SizeI{});
        VISOR_CHECK_EQ(source.pixel({0, 0}), Ink::black());
        VISOR_CHECK(!source.mask({0, 0}));
        painter.draw_pixels({}, source);
        painter.draw_pixels({}, source, Ink::white(), huge);
        painter.draw_pixels({}, source, ColorRole::Foreground, 1);
    }
    VISOR_CHECK_EQ(canvas.get({0, 0}), initial);
    VISOR_CHECK_EQ(canvas.get({1, 1}), initial);
}

void nested_subregions_keep_bit_and_row_offsets() {
    // Including nonzero padding catches a crop that accidentally invents a shorter stride.
    static constexpr std::array<std::uint8_t, 8> rows{
        0, 0, 0xff, 0x05, 0x40, 0xff, 0x02, 0x80,
    };
    constexpr PixelSource source{PixelFormat::Mono1, {.w = 11, .h = 3}, rows, 3};
    constexpr auto cropped = source.subregion({.pos = {3, 1}, .size = {.w = 8, .h = 2}});
    constexpr auto bits = cropped.subregion({.pos = {2, 0}, .size = {.w = 6, .h = 3}});
    static_assert(bits.valid() && bits.size() == SizeI{.w = 6, .h = 2});
    static_assert(bits.stride_bytes() == 3 && bits.format() == PixelFormat::Mono1);
    static_assert(bits.pixel({0, 0}) == Ink::white());
    static_assert(bits.pixel({3, 0}) == Ink::black());
    static_assert(bits.pixel({3, 1}) == Ink::white());
    static_assert(!bits.mask({-1, 0}) && !bits.mask({0, 2}) && !bits.mask({6, 0}));
    static_assert(!bits.subregion({.pos = {6, 0}, .size = {.w = 1, .h = 1}}).valid());
    constexpr auto left = bits.subregion({.pos = {-2, 0}, .size = {.w = 3, .h = 2}});
    static_assert(left.size().w == 1 && left.mask({0, 0}));

    Canvas<SizeI{.w = 6, .h = 2}, Xrgb8888Traits> canvas;
    const CanvasPainter painter{canvas};
    canvas.fill(0xff102030U);
    painter.draw_pixels({}, bits);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 6; ++x) {
            VISOR_CHECK_EQ(canvas.get({x, y}), source.pixel({5 + x, 1 + y}).argb);
        }
    }
}

void color_rows_need_neither_alignment_nor_final_padding() {
    // The first pixel starts one byte in. The X bytes are deliberately different,
    // and neither source includes the last row's trailing padding byte.
    alignas(std::uint32_t) constexpr std::array<std::uint8_t, 10> packed{
        0xee, 0x00, 0xf8, 0x00, 0x00, 0xdd, 0x10, 0x84, 0xe0, 0x07,
    };
    alignas(std::uint32_t) constexpr std::array<std::uint8_t, 18> xrgb{
        0xee, 0, 0, 0xff, 0, 0, 0, 0, 0xff, 0xdd, 0x84, 0x82, 0x84, 1, 0, 0xff, 0, 0xfa,
    };
    constexpr SizeI square{.w = 2, .h = 2};
    const std::array sources{
        PixelSource{PixelFormat::RGB565, square, std::span{packed}.subspan(1), 5},
        PixelSource{PixelFormat::XRGB8888, square, std::span{xrgb}.subspan(1), 9},
    };
    for (const auto& source : sources) {
        VISOR_CHECK(source.valid());
        VISOR_CHECK_EQ(source.pixel({0, 0}), Ink::from_rgb(0xff0000));
        VISOR_CHECK_EQ(source.pixel({1, 0}), Ink::black());
        VISOR_CHECK_EQ(source.pixel({0, 1}), Ink::from_rgb(0x848284));
        VISOR_CHECK_EQ(source.pixel({1, 1}), Ink::from_rgb(0x00ff00));
        Canvas<square, Xrgb8888Traits> deep;
        const CanvasPainter painter{deep};
        painter.draw_pixels({}, source);
        VISOR_CHECK_EQ(deep.get({0, 0}), 0xffff0000U);
        VISOR_CHECK_EQ(deep.get({1, 0}), 0xff000000U);
        VISOR_CHECK_EQ(deep.get({0, 1}), 0xff848284U);
        VISOR_CHECK_EQ(deep.get({1, 1}), 0xff00ff00U);
        Canvas<square, Rgb565Traits> reduced;
        CanvasPainter{reduced}.draw_pixels({}, source);
        VISOR_CHECK_EQ(reduced.get({0, 1}), std::uint16_t{0x8410});
        Canvas<square> mono;
        CanvasPainter{mono}.draw_pixels({}, source);
        VISOR_CHECK(mono.get({0, 1}));
        VISOR_CHECK(!mono.get({1, 0}));

        deep.fill(0xffabcdefU);
        painter.draw_pixels({}, source, Ink::black(), 1);
        VISOR_CHECK_EQ(deep.get({0, 0}), Ink::black().argb);
        VISOR_CHECK_EQ(deep.get({1, 0}), 0xffabcdefU);
        painter.draw_pixels({-1, -1}, source, ColorRole::Foreground, 2);
        VISOR_CHECK_EQ(deep.get({0, 0}), Ink::white().argb);
        VISOR_CHECK_EQ(deep.get({1, 0}), 0xffabcdefU);
        VISOR_CHECK_EQ(deep.get({1, 1}), Ink::white().argb);
        painter.draw_pixels({-1, -1}, source);
        VISOR_CHECK_EQ(deep.get({0, 0}), 0xff00ff00U);
        VISOR_CHECK_EQ(deep.get({1, 1}), Ink::white().argb);
    }
}

void clipping_preserves_scale_phase_at_integer_limits() {
    constexpr auto high = std::numeric_limits<int>::max();
    constexpr auto low = std::numeric_limits<int>::min();
    constexpr SizeI size{.w = 4, .h = 3};
    Canvas<size> canvas;
    const CanvasPainter painter{canvas};
    // Both visible coordinates fall in the second source block, not the first.
    painter.draw_pixels({low, low}, kDiagonal, Ink::white(), high);
    VISOR_CHECK(canvas.get({0, 0}) && canvas.get({3, 2}));
    painter.draw_pixels({high, high}, kDiagonal, Ink::black(), high);
    painter.draw_pixels({low, high}, kDiagonal);
    VISOR_CHECK(canvas.get({0, 0}) && canvas.get({3, 2}));
    painter.draw_pixels({low, 0}, kDiagonal, Ink::black(), high);
    VISOR_CHECK(canvas.get({0, 0}));

    constexpr RectI window{.pos = {high - 3, high - 2}, .size = size};
    const CanvasPainter tail{canvas, window};
    VISOR_CHECK_EQ(tail.visible_bounds(), window);
    canvas.set_clear(false);
    // The distance to INT_MAX from INT_MIN requires every bit in unsigned.
    tail.draw_pixels({low, low}, kDiagonal, Ink::white(), high);
    VISOR_CHECK(canvas.get({3, 2}));
    VISOR_CHECK(!canvas.get({3, 0}));
    canvas.set_clear(false);
    tail.draw_pixels({high - 4, high - 4}, kDiagonal, ColorRole::Foreground, 3);
    for (int y = 0; y < size.h; ++y) {
        for (int x = 0; x < size.w; ++x) {
            VISOR_CHECK_EQ(canvas.get({x, y}), ((x + 1) / 3 == (y + 2) / 3));
        }
    }
    tail.draw_pixels({high, high}, kDiagonal, Ink::black(), 1);
    VISOR_CHECK(!canvas.get({3, 2}));
    tail.draw_pixels({high, high}, kDiagonal);
    VISOR_CHECK(canvas.get({3, 2}));
}

void diagonal_at_scale_one_lands_pixel_per_bit() {
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    const CanvasPainter painter{canvas};
    painter.draw_pixels(PointI{2, 3}, kDiagonal, ColorRole::Foreground, 1);
    for (std::size_t step = 0; step < 8; ++step) {
        VISOR_CHECK(canvas.get(PointI{2 + static_cast<int>(step), 3 + static_cast<int>(step)}) ==
                    true);
    }
    VISOR_CHECK(canvas.get(PointI{3, 3}) == false);
    VISOR_CHECK(canvas.get(PointI{2, 4}) == false);
    VISOR_CHECK(canvas.get(PointI{10, 10}) == false);
}

void scale_two_grows_one_bit_into_a_block() {
    // Every lit source pixel becomes a 2x2 block at twice the coordinate.
    // Neighbour blocks stay disjoint (origins two apart), so a diagonal at
    // scale two lights exactly four pixels per step and leaves the off-diagonal
    // lanes dark.
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    const CanvasPainter painter{canvas};
    painter.draw_pixels(PointI{0, 0}, kDiagonal, ColorRole::Foreground, 2);
    for (std::size_t step = 0; step < 8; ++step) {
        const int x = 2 * static_cast<int>(step);
        const int y = x;
        VISOR_CHECK(canvas.get(PointI{x, y}) == true);
        VISOR_CHECK(canvas.get(PointI{x + 1, y}) == true);
        VISOR_CHECK(canvas.get(PointI{x, y + 1}) == true);
        VISOR_CHECK(canvas.get(PointI{x + 1, y + 1}) == true);
    }
    // Between two diagonal blocks: x=1,y=2 belongs to no lit source pixel.
    VISOR_CHECK(canvas.get(PointI{1, 2}) == false);
    VISOR_CHECK(canvas.get(PointI{2, 1}) == false);
}

void dark_pixels_paint_nothing() {
    // Ink transfer, not area overwrite: pre-lit canvas stays lit wherever the
    // bitmap is dark, so erasing around a bitmap is the caller's fill.
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    canvas.set_clear(true);
    const CanvasPainter painter{canvas};
    painter.draw_pixels(PointI{4, 4}, kDiagonal, ColorRole::Background, 1);
    // The dark majority of the glyph box keeps the canvas ink: (6, 4) and
    // (11, 4) sit inside the box but off the diagonal.
    VISOR_CHECK(canvas.get(PointI{5, 4}) == true);
    VISOR_CHECK(canvas.get(PointI{4, 5}) == true);
    VISOR_CHECK(canvas.get(PointI{6, 4}) == true);
    VISOR_CHECK(canvas.get(PointI{11, 4}) == true);
    // Exactly the diagonal carries the stroke's ink.
    for (std::size_t step = 0; step < 8; ++step) {
        VISOR_CHECK(canvas.get(PointI{4 + static_cast<int>(step), 4 + static_cast<int>(step)}) ==
                    false);
    }
}

void canvas_edge_clips_silently() {
    // An 8x8 glyph at (14, 14) on a 16x16 canvas: only the 2x2 corner of the
    // glyph fits, the rest names pixels the canvas does not have.
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    const CanvasPainter painter{canvas};
    painter.draw_pixels(PointI{14, 14}, kDiagonal, ColorRole::Foreground, 1);
    VISOR_CHECK(canvas.get(PointI{14, 14}) == true);
    VISOR_CHECK(canvas.get(PointI{15, 15}) == true);
    VISOR_CHECK(canvas.get(PointI{15, 14}) == false);
    VISOR_CHECK(canvas.get(PointI{14, 15}) == false);
}

void window_translates_and_clips() {
    // Chapter eleven's window: the buffer stores scene rect (2, 2, 8, 8); a
    // glyph drawn at scene (5, 4) lands shifted by the window origin, and the
    // parts the window does not store vanish.
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    const RectI window{.pos = PointI{2, 2}, .size = SizeI{.w = 8, .h = 8}};
    const CanvasPainter painter{canvas, window};
    painter.draw_pixels(PointI{5, 4}, kDiagonal, ColorRole::Foreground, 1);
    // Scene (5,4) is buffer (3,2): diagonal steps land at buffer
    // (3+step, 2+step). The window spans scene x in [2,10), so of the eight
    // steps only five fit (x = 5..9); steps five to seven name columns the
    // window does not store.
    for (std::size_t step = 0; step < 5; ++step) {
        VISOR_CHECK(canvas.get(PointI{3 + static_cast<int>(step), 2 + static_cast<int>(step)}) ==
                    true);
    }
    VISOR_CHECK(canvas.get(PointI{8, 7}) == false);
    VISOR_CHECK(canvas.get(PointI{9, 8}) == false);
    VISOR_CHECK(canvas.get(PointI{10, 9}) == false);
    // And nothing leaked into the untouched rows below the window.
    VISOR_CHECK(canvas.get(PointI{3, 10}) == false);
}

void strip_replay_matches_full_frame() {
    // The same glyph scene painted once whole and once strip-by-strip: strip
    // replays hit a glyph several times (at scale two even inside one strip),
    // and the two frames must agree pixel for pixel.
    const auto paint_scene = [](const auto& painter) {
        painter.draw_pixels(PointI{3, 2}, kChevron, ColorRole::Foreground, 1);
        painter.draw_pixels(PointI{5, 8}, kDiagonal, ColorRole::Foreground, 2);
        painter.draw_pixels(PointI{0, 0}, kChevron, ColorRole::Background, 1);
    };
    Canvas<SizeI{.w = 16, .h = 16}> whole;
    paint_scene(CanvasPainter<Canvas<SizeI{.w = 16, .h = 16}>>{whole});

    Canvas<SizeI{.w = 16, .h = 16}> replayed;
    for (int top = 0; top < 16; top += 6) {
        Canvas<SizeI{.w = 16, .h = 6}> strip;
        const RectI window{.pos = PointI{0, top}, .size = SizeI{.w = 16, .h = 6}};
        paint_scene(CanvasPainter<Canvas<SizeI{.w = 16, .h = 6}>>{strip, window});
        for (int y = 0; y < 6; ++y) {
            for (int x = 0; x < 16; ++x) {
                static_cast<void>(replayed.set(PointI{x, top + y}, strip.get(PointI{x, y})));
            }
        }
    }
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            VISOR_CHECK(whole.get(PointI{x, y}) == replayed.get(PointI{x, y}));
        }
    }
}

void clamp_and_default_scale() {
    // The declared default is scale one, and a nonsensical scale below one
    // clamps to one rather than painting nothing or dividing by anything.
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    const CanvasPainter painter{canvas};
    painter.draw_pixels(PointI{0, 0}, kDiagonal, ColorRole::Foreground, 0);
    VISOR_CHECK(canvas.get(PointI{0, 0}) == true);
    VISOR_CHECK(canvas.get(PointI{1, 0}) == false);
}

} // namespace

// NOLINTNEXTLINE(misc-use-internal-linkage) -- registry entry, called from main.cpp.
void run_bitmap_tests() {
    rejects_incomplete_or_impossible_sources();
    nested_subregions_keep_bit_and_row_offsets();
    color_rows_need_neither_alignment_nor_final_padding();
    clipping_preserves_scale_phase_at_integer_limits();
    diagonal_at_scale_one_lands_pixel_per_bit();
    scale_two_grows_one_bit_into_a_block();
    dark_pixels_paint_nothing();
    canvas_edge_clips_silently();
    window_translates_and_clips();
    strip_replay_matches_full_frame();
    clamp_and_default_scale();
}
