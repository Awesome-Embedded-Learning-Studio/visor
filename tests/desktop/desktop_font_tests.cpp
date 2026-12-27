#include "testing.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/layout/text_layout.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/runtime/application.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/label/label.hpp"

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::ColorRole;
using visor::ui::CanvasPainter;
using visor::ui::Font;
using visor::ui::FontDatabase;
using visor::ui::FontLoadError;
using visor::ui::Label;
using visor::ui::TextLayout;

constexpr int kFontPixels = 24;
constexpr std::string_view kMixed = "A 中文 A";
constexpr std::string_view kLatin = "Latin";
constexpr std::string_view kChinese = "visor-test-cjk";
constexpr auto kBackground = visor::canvas::Ink::from_rgb(0x234671).argb;
constexpr auto kForeground = visor::canvas::Ink::white().argb;
constexpr SizeI kFrameSize{.w = 116, .h = 48};
using ColorCanvas = visor::canvas::Canvas<kFrameSize, visor::canvas::Xrgb8888Traits>;

std::string utf8_path(const std::filesystem::path& path) {
    const auto utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

void checks_font_loading(const std::filesystem::path& fixtures, FontDatabase& fonts) {
    VISOR_CHECK(FontDatabase::supports_file_loading());
    VISOR_CHECK(fonts.add_file("\xff") == std::unexpected(FontLoadError::FileUnreadable));
    VISOR_CHECK(fonts.add_file(utf8_path(fixtures / "missing.ttf")) ==
                std::unexpected(FontLoadError::FileUnreadable));
    VISOR_CHECK(fonts.add_file(utf8_path(fixtures / "make_test_fonts.py")) ==
                std::unexpected(FontLoadError::FaceUnavailable));
    VISOR_CHECK(fonts.add_file(utf8_path(fixtures / "visor-test-latin.ttf"), kLatin) == kLatin);
    VISOR_CHECK(fonts.add_file(utf8_path(fixtures / "visor-test-latin-bold.ttf"), kLatin) ==
                kLatin);
    VISOR_CHECK(fonts.add_file(utf8_path(fixtures / "visor-test-cjk.otf")) == kChinese);
    fonts.set_default_family(kLatin);
}

void lays_out_mixed_text_with_matching_and_fallback(FontDatabase& fonts) {
    constexpr std::array fallbacks{std::string_view{"unregistered"}, kChinese, kChinese};
    const Font font{.family = "unregistered", .pixel_size = kFontPixels};
    const TextLayout missing{fonts, font, "中"};
    const auto missing_runs = missing.glyph_runs();
    VISOR_CHECK_EQ(missing_runs.size(), 1U);
    if (missing_runs.size() == 1) {
        const auto glyphs = missing_runs.front().glyphs();
        VISOR_CHECK_EQ(glyphs.size(), 1U);
        if (glyphs.size() == 1) {
            VISOR_CHECK_EQ(glyphs.front().id, 0U);
        }
    }

    fonts.set_fallback_families(fallbacks);
    const TextLayout layout{fonts, font, kMixed};
    const auto runs = layout.glyph_runs();
    VISOR_CHECK_EQ(runs.size(), 3U);
    if (runs.size() != 3) {
        return;
    }
    VISOR_CHECK_EQ(runs[0].family(), kLatin);
    VISOR_CHECK_EQ(runs[1].family(), kChinese);
    VISOR_CHECK_EQ(runs[2].family(), kLatin);
    VISOR_CHECK_EQ(runs[0].glyphs().size(), 2U);
    VISOR_CHECK_EQ(runs[1].glyphs().size(), 2U);
    VISOR_CHECK_EQ(runs[2].glyphs().size(), 2U);
    if (runs[0].glyphs().size() != 2 || runs[1].glyphs().size() != 2 ||
        runs[2].glyphs().size() != 2) {
        return;
    }
    const auto first = runs[0].glyphs().front();
    const auto zhong = runs[1].glyphs().front();
    const auto wen = runs[1].glyphs().back();
    const auto last = runs[2].glyphs().back();
    VISOR_CHECK(zhong.id != 0);
    VISOR_CHECK(wen.id != 0);
    VISOR_CHECK(zhong.id != wen.id);
    VISOR_CHECK_EQ(zhong.text_offset, 2U);
    VISOR_CHECK_EQ(wen.text_offset, 5U);
    VISOR_CHECK_EQ(last.text_offset, 9U);
    VISOR_CHECK_EQ(first.position.y, zhong.position.y);
    VISOR_CHECK_EQ(first.position.y, last.position.y);
    VISOR_CHECK(first.position.x < zhong.position.x);
    VISOR_CHECK(zhong.position.x < wen.position.x);
    VISOR_CHECK(wen.position.x < last.position.x);

    const TextLayout latin{fonts, font, "A "};
    const TextLayout chinese{fonts, font, "中文"};
    const TextLayout tail{fonts, font, " A"};
    VISOR_CHECK_EQ(layout.advance_size().w,
                   latin.advance_size().w + chinese.advance_size().w + tail.advance_size().w);
    VISOR_CHECK_EQ(zhong.position.x, latin.advance_size().w);
    VISOR_CHECK(layout.ink_bounds().pos.x < 0);
    const TextLayout lines{fonts, font, "A\r\n中\n"};
    VISOR_CHECK_EQ(lines.glyph_runs().size(), 2U);
    VISOR_CHECK_EQ(lines.advance_size().h, 3 * layout.advance_size().h);
    const TextLayout bold{fonts, Font{.family = "Latin", .pixel_size = kFontPixels, .weight = 700},
                          "A "};
    VISOR_CHECK(bold.advance_size().w > latin.advance_size().w);
    VISOR_CHECK_EQ(fonts.cached_glyph_bytes(), 0U);
}

void label_draws_the_measured_text(FontDatabase& fonts) {
    const Font font{.family = "Latin", .pixel_size = kFontPixels};
    const TextLayout layout{fonts, font, kMixed};
    constexpr PointI origin{6, 4};
    Label label{fonts, origin, kMixed, font};
    VISOR_CHECK_EQ(label.bounds(), (RectI{.pos = origin, .size = layout.bounds().size}));
    VISOR_CHECK_EQ(fonts.cached_glyph_bytes(), 0U);

    ColorCanvas rendered;
    rendered.fill(kBackground);
    label.draw(CanvasPainter{rendered});
    const auto bytes = fonts.cached_glyph_bytes();
    VISOR_CHECK(bytes > 0);

    ColorCanvas expected;
    expected.fill(kBackground);
    const auto offset = layout.bounds().pos;
    layout.draw(CanvasPainter{expected}, {origin.x - offset.x, origin.y - offset.y},
                ColorRole::Foreground);
    VISOR_CHECK(std::ranges::equal(rendered.pixels(), expected.pixels()));
    VISOR_CHECK_EQ(fonts.cached_glyph_bytes(), bytes);

    bool saw_edge = false;
    bool saw_chinese = false;
    for (int y = 0; y < kFrameSize.h; ++y) {
        for (int x = 0; x < kFrameSize.w; ++x) {
            const auto pixel = rendered.get({x, y});
            const bool painted = pixel != kBackground;
            saw_edge |= painted && pixel != kForeground;
            saw_chinese |= painted && x > 36 && x < 60;
            if (painted) {
                VISOR_CHECK(label.bounds().contains({x, y}));
            }
        }
    }
    VISOR_CHECK(saw_edge);
    VISOR_CHECK(saw_chinese);

    constexpr RectI window{.pos = {0, 11}, .size = {.w = kFrameSize.w, .h = 10}};
    using Strip = visor::canvas::Canvas<window.size, visor::canvas::Xrgb8888Traits>;
    Strip strip;
    strip.fill(kBackground);
    label.draw(CanvasPainter{strip, window});
    for (int y = 0; y < window.size.h; ++y) {
        for (int x = 0; x < window.size.w; ++x) {
            VISOR_CHECK_EQ(strip.get({x, y}), rendered.get({x, window.pos.y + y}));
        }
    }

    label.set_text("中文");
    const TextLayout chinese{fonts, font, "中文"};
    VISOR_CHECK_EQ(label.bounds(), (RectI{.pos = origin, .size = chinese.bounds().size}));
    VISOR_CHECK(label.set_device_scale(1.5));
    const TextLayout large{fonts, font, "中文", 1.5};
    VISOR_CHECK_EQ(label.bounds().pos, origin);
    VISOR_CHECK_EQ(label.bounds().size, large.bounds().size);
    VISOR_CHECK(large.advance_size().w > chinese.advance_size().w);

    label.set_text("A ");
    const int regular_width = label.bounds().size.w;
    const Font bold{.family = "Latin", .pixel_size = kFontPixels, .weight = 700};
    VISOR_CHECK(label.set_font(bold));
    const TextLayout bold_layout{fonts, bold, "A ", 1.5};
    VISOR_CHECK_EQ(label.text(), "A ");
    VISOR_CHECK_EQ(label.bounds(), (RectI{.pos = origin, .size = bold_layout.bounds().size}));
    VISOR_CHECK(label.bounds().size.w > regular_width);
}

void shares_one_bounded_cache_across_sizes(std::string_view file) {
    const auto draw_a = [](const FontDatabase& fonts, int pixels) {
        const TextLayout layout{fonts, Font{.pixel_size = pixels}, "A"};
        ColorCanvas canvas;
        canvas.fill(kBackground);
        layout.draw(CanvasPainter{canvas}, {4, 2}, ColorRole::Foreground);
        return canvas;
    };
    FontDatabase full;
    VISOR_CHECK(full.add_file(file).has_value());
    const auto small = draw_a(full, kFontPixels);
    const auto small_bytes = full.cached_glyph_bytes();
    const auto large = draw_a(full, 2 * kFontPixels);
    const auto large_bytes = full.cached_glyph_bytes() - small_bytes;
    VISOR_CHECK(small_bytes > 0);
    VISOR_CHECK(large_bytes > small_bytes);

    FontDatabase limited{large_bytes};
    VISOR_CHECK(limited.add_file(file).has_value());
    VISOR_CHECK(std::ranges::equal(draw_a(limited, kFontPixels).pixels(), small.pixels()));
    VISOR_CHECK_EQ(limited.cached_glyph_bytes(), small_bytes);
    VISOR_CHECK(std::ranges::equal(draw_a(limited, 2 * kFontPixels).pixels(), large.pixels()));
    VISOR_CHECK_EQ(limited.cached_glyph_bytes(), large_bytes);
    VISOR_CHECK(std::ranges::equal(draw_a(limited, kFontPixels).pixels(), small.pixels()));
    VISOR_CHECK_EQ(limited.cached_glyph_bytes(), small_bytes);

    FontDatabase uncached{0};
    VISOR_CHECK(uncached.add_file(file).has_value());
    VISOR_CHECK(std::ranges::equal(draw_a(uncached, kFontPixels).pixels(), small.pixels()));
    VISOR_CHECK_EQ(uncached.cached_glyph_bytes(), 0U);
}

void configures_default_labels_from_the_application(const std::filesystem::path& fixtures) {
    using visor::ui::Application;
    Label inherited{PointI{3, 4}, "A"};
    const auto bitmap_size = inherited.bounds().size;
    VISOR_CHECK(Application::add_font_file(utf8_path(fixtures / "visor-test-latin.ttf"), kLatin) ==
                kLatin);
    VISOR_CHECK(inherited.bounds().size != bitmap_size);
    Application::set_default_font({.family = "Latin", .pixel_size = kFontPixels});
    Label fixed{PointI{3, 4}, "A"};
    VISOR_CHECK(fixed.set_font({.family = "Latin", .pixel_size = kFontPixels}));
    const auto fixed_size = fixed.bounds().size;
    VISOR_CHECK_EQ(inherited.bounds().size, fixed_size);
    Application::set_default_font({.family = "Latin", .pixel_size = 2 * kFontPixels});
    VISOR_CHECK(inherited.bounds().size.w > fixed_size.w);
    VISOR_CHECK_EQ(inherited.bounds().pos, (PointI{3, 4}));
    VISOR_CHECK_EQ(fixed.bounds().size, fixed_size);
}

void blends_coverage_on_rgb565_and_mono() {
    constexpr RectI window{.pos = {4, 6}, .size = {.w = 2, .h = 1}};
    using Strip = visor::canvas::Canvas<window.size, visor::canvas::Rgb565Traits>;
    constexpr std::array coverage{std::uint8_t{127}, std::uint8_t{128}, std::uint8_t{255}};
    const visor::draw::CoverageBitmap mask{
        .size = {.w = 3, .h = 1},
        .pixels = coverage.data(),
        .stride = 3,
    };
    constexpr auto blue = visor::canvas::Ink::from_rgb(0x0000ff);
    constexpr auto red = visor::canvas::Ink::from_rgb(0xff0000);
    const visor::ui::Theme theme{.foreground = red};
    Strip strip;
    strip.fill(Strip::Traits::from_ink(blue));
    const CanvasPainter painter{strip, window, theme};
    painter.draw_coverage({3, 6}, mask, ColorRole::Foreground);
    VISOR_CHECK_EQ(strip.get({0, 0}),
                   Strip::Traits::from_ink(visor::canvas::Ink::from_rgb(0x80007f)));
    VISOR_CHECK_EQ(strip.get({1, 0}), Strip::Traits::from_ink(red));

    visor::canvas::Canvas<SizeI{.w = 3, .h = 1}> mono;
    CanvasPainter{mono}.draw_coverage({0, 0}, mask, ColorRole::Foreground);
    VISOR_CHECK(!mono.get({0, 0}));
    VISOR_CHECK(mono.get({1, 0}));
    VISOR_CHECK(mono.get({2, 0}));
}

} // namespace

int main() {
    const auto fixtures = std::filesystem::path{__FILE__}.parent_path() / "fixtures";
    FontDatabase fonts;
    checks_font_loading(fixtures, fonts);
    if (visor::testing::failure_count() == 0) {
        lays_out_mixed_text_with_matching_and_fallback(fonts);
        label_draws_the_measured_text(fonts);
        shares_one_bounded_cache_across_sizes(utf8_path(fixtures / "visor-test-latin.ttf"));
        configures_default_labels_from_the_application(fixtures);
    }
    blends_coverage_on_rgb565_and_mono();
    return visor::testing::failure_count() == 0 ? 0 : 1;
}
