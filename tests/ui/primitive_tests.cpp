#include "cases.hpp"
#include "testing.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/display.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/clipped_painter.hpp"
#include "visor/ui/primitives/image/image.hpp"
#include "visor/ui/primitives/rectangle/rectangle.hpp"
#include "visor/ui/primitives/separator/separator.hpp"
#include "visor/ui/runtime/dirty_regions.hpp"
#include "visor/ui/style/theme.hpp"

#include <array>
#include <cstdint>
#include <limits>

namespace {

using visor::base::RectI;
using visor::canvas::Canvas;
using visor::canvas::ColorRole;
using visor::canvas::Xrgb8888Traits;
using visor::draw::PixelSource;
using visor::host::PixelFormat;
using visor::ui::CanvasPainter;
using visor::ui::DirtyRegions;
using visor::ui::Image;
using visor::ui::ImageFit;
using visor::ui::kColorTheme;
using visor::ui::Orientation;

using Frame = Canvas<{.w = 12, .h = 10}, Xrgb8888Traits>;
constexpr std::uint32_t kPaper = 0xff243140U;

void check_repaint(DirtyRegions& dirty, RectI area) {
    VISOR_CHECK_EQ(dirty.count(), 1U);
    if (dirty.count() == 1) {
        VISOR_CHECK_EQ(dirty.at(0), area);
    }
    dirty.clear();
}

void check_rectangle() {
    constexpr RectI area{.pos = {2, 1}, .size = {.w = 8, .h = 7}};
    Frame frame;
    frame.fill(kPaper);
    const CanvasPainter painter{frame, kColorTheme};
    visor::ui::Rectangle panel{area};
    panel.fill = ColorRole::Background;
    panel.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 1}), kColorTheme.background.argb);

    DirtyRegions dirty;
    panel.set_dirty_sink(&dirty);
    panel.set_fill(ColorRole::Accent);
    check_repaint(dirty, area);
    panel.set_border(ColorRole::Foreground, 2);
    check_repaint(dirty, area);
    panel.set_corner_radius({.top_left = 3});
    check_repaint(dirty, area);
    panel.set_fill(ColorRole::Accent);
    panel.set_border(ColorRole::Foreground, 2);
    panel.set_corner_radius({.top_left = 3});
    VISOR_CHECK_EQ(dirty.count(), 0U);

    frame.fill(kPaper);
    panel.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 1}), kPaper);
    VISOR_CHECK_EQ(frame.get({5, 1}), kColorTheme.foreground.argb);
    VISOR_CHECK_EQ(frame.get({8, 2}), kColorTheme.foreground.argb);
    VISOR_CHECK_EQ(frame.get({9, 7}), kColorTheme.foreground.argb);
    VISOR_CHECK_EQ(frame.get({6, 4}), kColorTheme.accent.argb);
    VISOR_CHECK_EQ(frame.get({10, 4}), kPaper);
    panel.set_corner_radius({});
    panel.set_border(ColorRole::Foreground, -1);
    panel.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 1}), kColorTheme.accent.argb);
    VISOR_CHECK_EQ(frame.get({9, 7}), kColorTheme.accent.argb);
}

void check_separator() {
    constexpr RectI area{.pos = {1, 2}, .size = {.w = 9, .h = 5}};
    Frame frame;
    frame.fill(kPaper);
    const CanvasPainter painter{frame, kColorTheme};
    visor::ui::Separator rule{area};
    rule.draw(painter);
    VISOR_CHECK_EQ(frame.get({1, 4}), kColorTheme.border.argb);
    VISOR_CHECK_EQ(frame.get({9, 4}), kColorTheme.border.argb);
    VISOR_CHECK_EQ(frame.get({10, 4}), kPaper);
    VISOR_CHECK_EQ(frame.get({1, 3}), kPaper);

    DirtyRegions dirty;
    rule.set_dirty_sink(&dirty);
    rule.set_color(ColorRole::Accent);
    check_repaint(dirty, area);
    rule.set_orientation(Orientation::Vertical);
    check_repaint(dirty, area);
    rule.set_thickness(3);
    check_repaint(dirty, area);
    rule.set_orientation(Orientation::Vertical);
    rule.set_color(ColorRole::Accent);
    rule.set_thickness(3);
    VISOR_CHECK_EQ(dirty.count(), 0U);

    frame.fill(kPaper);
    rule.draw(painter);
    VISOR_CHECK_EQ(frame.get({4, 2}), kColorTheme.accent.argb);
    VISOR_CHECK_EQ(frame.get({6, 6}), kColorTheme.accent.argb);
    VISOR_CHECK_EQ(frame.get({3, 2}), kPaper);
    VISOR_CHECK_EQ(frame.get({7, 6}), kPaper);
    rule.set_thickness(100);
    rule.draw(painter);
    VISOR_CHECK_EQ(frame.get({1, 2}), kColorTheme.accent.argb);
    VISOR_CHECK_EQ(frame.get({10, 2}), kPaper);
    rule.set_thickness(0);
    frame.fill(kPaper);
    rule.draw(painter);
    VISOR_CHECK_EQ(frame.get({5, 4}), kPaper);

    const RectI far{.pos = {0, std::numeric_limits<int>::max()}, .size = area.size};
    visor::ui::Separator{far}.draw(painter);
    VISOR_CHECK_EQ(frame.get({0, 1}), kPaper);
}

// Two RGB565 rows: red, green, blue, white and their complements. A crop or
// a strip that restarts its sampling phase picks a different color.
constexpr std::array<std::uint8_t, 16> kTiles{
    0x00, 0xf8, 0xe0, 0x07, 0x1f, 0x00, 0xff, 0xff, 0xff, 0x07, 0x1f, 0xf8, 0xe0, 0xff, 0x00, 0x00,
};
constexpr PixelSource kSource{PixelFormat::RGB565, {.w = 4, .h = 2}, kTiles, 8};

void check_image() {
    Frame frame;
    const CanvasPainter painter{frame};
    constexpr RectI area{.pos = {2, 1}, .size = {.w = 8, .h = 8}};
    Image image{area, kSource};
    frame.fill(kPaper);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 1}), 0xffff0000U);
    VISOR_CHECK_EQ(frame.get({5, 2}), 0xff000000U);
    VISOR_CHECK_EQ(frame.get({6, 1}), kPaper);

    DirtyRegions dirty;
    image.set_dirty_sink(&dirty);
    image.set_fit(ImageFit::Center);
    check_repaint(dirty, area);
    image.set_fit(ImageFit::Center);
    VISOR_CHECK_EQ(dirty.count(), 0U);
    frame.fill(kPaper);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({4, 4}), 0xffff0000U);
    VISOR_CHECK_EQ(frame.get({7, 5}), 0xff000000U);
    VISOR_CHECK_EQ(frame.get({3, 4}), kPaper);

    image.set_fit(ImageFit::Contain);
    frame.fill(kPaper);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 2}), kPaper);
    VISOR_CHECK_EQ(frame.get({2, 3}), 0xffff0000U);
    VISOR_CHECK_EQ(frame.get({3, 4}), 0xffff0000U);
    VISOR_CHECK_EQ(frame.get({4, 4}), 0xff00ff00U);
    VISOR_CHECK_EQ(frame.get({9, 6}), 0xff000000U);
    VISOR_CHECK_EQ(frame.get({9, 7}), kPaper);

    image.set_fit(ImageFit::Cover);
    frame.fill(kPaper);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({1, 1}), kPaper);
    VISOR_CHECK_EQ(frame.get({2, 1}), 0xff00ff00U);
    VISOR_CHECK_EQ(frame.get({5, 4}), 0xff00ff00U);
    VISOR_CHECK_EQ(frame.get({6, 5}), 0xffffff00U);
    VISOR_CHECK_EQ(frame.get({9, 8}), 0xffffff00U);
    VISOR_CHECK_EQ(frame.get({10, 8}), kPaper);

    image.set_bounds({.pos = {2, 3}, .size = {.w = 2, .h = 1}});
    image.set_fit(ImageFit::Center);
    frame.fill(kPaper);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 3}), 0xff00ff00U);
    VISOR_CHECK_EQ(frame.get({3, 3}), 0xff0000ffU);
    VISOR_CHECK_EQ(frame.get({4, 3}), kPaper);
    VISOR_CHECK_EQ(frame.get({2, 4}), kPaper);
    image.set_fit(ImageFit::Contain);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 3}), 0xffff00ffU);
    VISOR_CHECK_EQ(frame.get({3, 3}), 0xff000000U);

    auto bytes = kTiles;
    const PixelSource view{PixelFormat::RGB565, {.w = 4, .h = 2}, bytes, 8};
    image.set_fit(ImageFit::Original);
    image.set_source(view);
    dirty.clear();
    bytes[1] = 0;
    image.set_source(view);
    check_repaint(dirty, image.bounds());
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 3}), 0xff000000U);
    image.set_source({});
    frame.fill(kPaper);
    image.draw(painter);
    VISOR_CHECK_EQ(frame.get({2, 3}), kPaper);
}

void check_strips() {
    // The window cuts both axes. A non-integral scaling ratio makes a local
    // sample origin disagree with the frame, even when both clips are correct.
    Frame frame;
    Frame translated;
    const CanvasPainter painter{translated};
    Canvas<{.w = 5, .h = 3}, Xrgb8888Traits> strip;
    constexpr RectI window{.pos = {1, 1}, .size = {.w = 5, .h = 3}};
    constexpr RectI clip{.pos = {4, 3}, .size = window.size};
    const visor::ui::ClippedPainter local{painter, clip, {3, 2}};
    constexpr RectI wide{.pos = {-1, 0}, .size = {.w = 10, .h = 7}};
    constexpr RectI narrow{.pos = {0, -1}, .size = {.w = 7, .h = 3}};
    for (const auto fit :
         {ImageFit::Original, ImageFit::Center, ImageFit::Contain, ImageFit::Cover}) {
        for (const auto box : {wide, narrow}) {
            const Image image{box, kSource, fit};
            frame.fill(kPaper);
            translated.fill(kPaper);
            strip.fill(kPaper);
            image.draw(CanvasPainter{frame});
            image.draw(CanvasPainter{strip, window});
            image.draw(local);
            VISOR_CHECK_EQ(translated.get({3, 3}), kPaper);
            VISOR_CHECK_EQ(translated.get({9, 3}), kPaper);
            for (int y = 0; y < window.size.h; ++y) {
                for (int x = 0; x < window.size.w; ++x) {
                    VISOR_CHECK_EQ(strip.get({x, y}), frame.get({x + 1, y + 1}));
                    VISOR_CHECK_EQ(strip.get({x, y}), translated.get({x + 4, y + 3}));
                }
            }
        }
    }
}

} // namespace

void run_primitive_tests() {
    check_rectangle();
    check_separator();
    check_image();
    check_strips();
}
