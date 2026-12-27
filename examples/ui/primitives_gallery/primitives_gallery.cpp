// A display-free gallery. Run primitives_gallery [--snapshot] [path.ppm].
// The landscape is drawn once at native resolution. All five views borrow
// those same rows, including the large preview at the left.

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/bindings/display.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/primitives/image/image.hpp"
#include "visor/ui/primitives/rectangle/rectangle.hpp"
#include "visor/ui/primitives/separator/separator.hpp"
#include "visor/ui/shapes/shapes.hpp"
#include "visor/ui/style/theme.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <ios>
#include <print>
#include <string_view>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::ColorRole;
using visor::canvas::Ink;
using visor::draw::PixelSource;
using visor::ui::Image;
using visor::ui::ImageFit;
using visor::ui::LineStyle;
using visor::ui::Painter;

constexpr SizeI kScreen{.w = 1024, .h = 680};
constexpr SizeI kPicture{.w = 96, .h = 48};
using Frame = visor::canvas::Canvas<kScreen, visor::canvas::Xrgb8888Traits>;
using Picture = visor::canvas::Canvas<kPicture, visor::canvas::Xrgb8888Traits>;

constexpr auto kMint = Ink::from_rgb(0x64efd1);
constexpr auto kLilac = Ink::from_rgb(0xada0ff);
constexpr auto kCoral = Ink::from_rgb(0xff836a);
constexpr auto kSun = Ink::from_rgb(0xffdc7e);
constexpr visor::ui::Theme kTheme{
    .background = Ink::from_rgb(0x101625),
    .foreground = Ink::from_rgb(0xf6f4e9),
    .muted = Ink::from_rgb(0xa7b9d6),
    .accent = kMint,
    .on_accent = Ink::from_rgb(0x101625),
    .border = Ink::from_rgb(0x34415a),
    .disabled = Ink::from_rgb(0x1b2438),
};

constexpr RectI box(int x, int y, int width, int height) noexcept {
    return {.pos = {x, y}, .size = {.w = width, .h = height}};
}

void caption(const Painter& p, PointI at, std::string_view text, Ink ink, int scale = 2) {
    visor::ui::draw_text(p, at, visor::ui::kDefaultBitmapFont, text, ink, scale);
}

// The view is a palette of horizontal bands, with the far and near shore
// clipped by the small canvas. No image codec or floating point is involved.
void landscape(const Painter& p) {
    constexpr std::array sky{
        0x3e397cU, 0x514288U, 0x674c94U, 0x87569cU, 0xab619dU, 0xcf6b97U,
        0xeb788eU, 0xfe8b80U, 0xff9b77U, 0xffae73U, 0xffbd77U,
    };
    int y = 0;
    for (const auto rgb : sky) {
        p.fill(box(0, y, 96, 3), Ink::from_rgb(rgb));
        y += 3;
    }
    for (const auto point : std::array{
             PointI{7, 5},
             PointI{19, 8},
             PointI{37, 4},
             PointI{53, 6},
             PointI{76, 3},
             PointI{85, 8},
             PointI{92, 4},
         }) {
        p.plot(point, kTheme.foreground);
    }
    fill_circle(p, {61, 19}, 11, kSun);
    fill_circle(p, {61, 19}, 9, Ink::from_rgb(0xfff1af));
    p.fill(box(52, 23, 20, 1), Ink::from_rgb(0xff9b77));
    p.fill(box(55, 26, 13, 1), Ink::from_rgb(0xff9b77));

    constexpr std::array ridge{
        PointI{0, 18},  PointI{9, 22},  PointI{23, 11}, PointI{36, 22},
        PointI{40, 20}, PointI{55, 30}, PointI{67, 25}, PointI{72, 26},
        PointI{86, 15}, PointI{96, 21}, PointI{96, 32}, PointI{0, 32},
    };
    fill_polygon(p, ridge, Ink::from_rgb(0x73518b));
    fill_triangle(p, {23, 11}, {12, 20}, {28, 16}, Ink::from_rgb(0xf295a1));
    constexpr std::array shore{
        PointI{0, 17},  PointI{16, 26}, PointI{24, 23}, PointI{37, 28},
        PointI{49, 31}, PointI{65, 30}, PointI{77, 26}, PointI{81, 26},
        PointI{96, 18}, PointI{96, 32}, PointI{0, 32},
    };
    fill_polygon(p, shore, Ink::from_rgb(0x373368));
    p.fill(box(0, 32, 96, 16), Ink::from_rgb(0x564e9b));
    p.fill(box(0, 37, 96, 11), Ink::from_rgb(0x414585));
    p.fill(box(0, 43, 96, 5), Ink::from_rgb(0x303564));
    for (const auto glint : std::array{
             box(43, 32, 35, 1),
             box(52, 34, 15, 1),
             box(57, 36, 14, 1),
             box(50, 38, 13, 1),
             box(60, 40, 6, 1),
             box(56, 42, 5, 1),
             box(61, 45, 3, 1),
         }) {
        p.fill(glint, kCoral);
    }
    p.fill(box(55, 32, 11, 1), kSun);
    p.fill(box(59, 34, 5, 1), kSun);
    constexpr auto night = Ink::from_rgb(0x191e40);
    fill_triangle(p, {0, 28}, {46, 48}, {0, 48}, night);
    fill_triangle(p, {96, 31}, {96, 48}, {64, 48}, night);
    for (const auto tree : std::array{
             PointI{3, 14},
             PointI{9, 19},
             PointI{16, 24},
             PointI{24, 28},
             PointI{81, 29},
             PointI{88, 23},
             PointI{94, 19},
         }) {
        fill_triangle(p, tree, tree + PointI{-3, 10}, tree + PointI{4, 10}, night);
        fill_triangle(p, tree + PointI{0, 4}, tree + PointI{-5, 17}, tree + PointI{6, 17}, night);
    }
}

void header(const Painter& p) {
    p.fill({.size = kScreen}, ColorRole::Background);
    fill_circle(p, {57, 48}, 17, kMint);
    fill_triangle(p, {56, 64}, {72, 33}, {88, 64}, kCoral);
    caption(p, {107, 35}, "VISOR", kTheme.foreground, 4);
    caption(p, {253, 35}, "/ PRIMITIVES", kTheme.muted, 4);
    caption(p, {750, 42}, "XRGB8888", kTheme.muted);
    int x = 876;
    for (const auto ink : {kMint, kLilac, kCoral, kSun}) {
        fill_circle(p, {x, 48}, 10, ink);
        x += 32;
    }
    visor::ui::Separator{box(40, 92, 944, 1)}.draw(p);
}

void image_views(const Painter& p, const PixelSource& source) {
    caption(p, {40, 119}, "PIXEL SOURCE", kMint);
    caption(p, {461, 119}, "96 x 48  / 6x", kTheme.muted);
    Image{box(40, 152, 576, 288), source, ImageFit::Contain}.draw(p);

    const auto view = [&](PointI pos, std::string_view name, ImageFit fit) {
        caption(p, pos, name, kTheme.foreground);
        const RectI area = box(pos.x, pos.y + 33, 162, 112);
        p.fill(area, ColorRole::Disabled);
        Image{area, source, fit}.draw(p);
    };
    view({642, 119}, "ORIGINAL", ImageFit::Original);
    view({822, 119}, "CENTER", ImageFit::Center);
    view({642, 295}, "CONTAIN", ImageFit::Contain);
    view({822, 295}, "COVER", ImageFit::Cover);
}

void panel(const Painter& p, int x, std::string_view title) {
    visor::ui::Rectangle face{box(x, 472, 221, 168)};
    face.set_fill(ColorRole::Disabled);
    face.set_border(ColorRole::Border);
    face.set_corner_radius(
        {.top_left = 15, .top_right = 15, .bottom_right = 15, .bottom_left = 15});
    face.draw(p);
    caption(p, {x + 20, 492}, title, kTheme.foreground);
}

void shapes(const Painter& p) {
    panel(p, 40, "STROKES");
    draw_line(p, {62, 537}, {237, 537}, kLilac, {.width = 3, .style = LineStyle::Dashed});
    draw_line(p, {62, 556}, {237, 556}, kCoral, {.width = 3, .style = LineStyle::Dotted});
    constexpr std::array path{
        PointI{62, 613}, PointI{97, 586}, PointI{141, 602}, PointI{192, 579}, PointI{238, 595},
    };
    draw_polyline(p, path, kMint, {.width = 3});
    for (const auto dot : path) {
        fill_circle(p, dot, 5, kMint);
        fill_circle(p, dot, 2, kTheme.background);
    }

    panel(p, 281, "ELLIPSES");
    fill_circle(p, {391, 571}, 39, kLilac);
    draw_circle(p, {391, 571}, 45, kLilac, 2);
    draw_ellipse(p, box(305, 552, 173, 42), kMint, 3);
    fill_ellipse(p, box(445, 580, 19, 13), kSun);

    panel(p, 522, "ARCS + SECTORS");
    constexpr PointI center{632, 571};
    draw_arc(p, center, 47, -90, 224, kMint, 7);
    draw_arc(p, center, 47, 141, 122, kLilac, 7);
    fill_sector(p, center, 32, -90, 100, kSun);
    fill_sector(p, center, 32, 17, 242, kCoral);

    panel(p, 763, "POLYGONS");
    constexpr std::array polygon{
        PointI{845, 526}, PointI{884, 548}, PointI{884, 592},
        PointI{845, 615}, PointI{806, 592}, PointI{806, 548},
    };
    fill_polygon(p, polygon, kCoral);
    draw_polygon(p, polygon, kSun, {.width = 2});
    fill_triangle(p, {907, 533}, {863, 608}, {951, 608}, kMint);
    draw_triangle(p, {907, 556}, {886, 595}, {928, 595}, kTheme.background, {.width = 3});
}

bool write_ppm(const Frame& frame, const char* path) {
    std::ofstream file{path, std::ios::binary};
    if (!file) {
        return false;
    }
    file << "P6\n" << kScreen.w << ' ' << kScreen.h << "\n255\n";
    const auto pixels = frame.pixels();
    std::array<char, Frame::kWidth * 3> row{};
    for (std::size_t y = 0; y < Frame::kHeight; ++y) {
        // XRGB8888 canvas rows store B, G, R, X. PPM needs R, G, B.
        const auto line = pixels.subspan(y * Frame::kStrideBytes, Frame::kStrideBytes);
        for (std::size_t x = 0; x < Frame::kWidth; ++x) {
            row[x * 3] = static_cast<char>(line[(x * 4) + 2]);
            row[(x * 3) + 1] = static_cast<char>(line[(x * 4) + 1]);
            row[(x * 3) + 2] = static_cast<char>(line[x * 4]);
        }
        file.write(row.data(), row.size());
    }
    file.close();
    return !file.fail();
}

} // namespace

int main(int argc, char* const* argv) {
    const char* path = "primitives_gallery.ppm";
    if (argc == 3 && std::string_view{argv[1]} == "--snapshot") {
        path = argv[2];
    } else if (argc == 2 && !std::string_view{argv[1]}.starts_with("--")) {
        path = argv[1];
    } else if (argc != 1) {
        std::println(stderr, "usage: primitives_gallery [--snapshot path.ppm | path.ppm]");
        return 1;
    }
    Picture picture;
    landscape(visor::ui::CanvasPainter{picture});
    const PixelSource source{visor::host::PixelFormat::XRGB8888, kPicture, picture.pixels(),
                             Picture::kStrideBytes};
    // A desktop-sized frame should not depend on the process's stack limit.
    static Frame frame;
    const visor::ui::CanvasPainter painter{frame, kTheme};
    header(painter);
    image_views(painter, source);
    shapes(painter);
    if (!write_ppm(frame, path)) {
        std::println(stderr, "primitives_gallery: cannot write {}", path);
        return 1;
    }
    std::println("primitives_gallery: {} x {} -> {}", kScreen.w, kScreen.h, path);
    return 0;
}
