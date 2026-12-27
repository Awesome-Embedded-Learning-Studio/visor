#include "cases.hpp"
#include "testing.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/canvas_painter.hpp"

#include <cstddef>
#include <cstdint>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::Canvas;
using visor::canvas::ColorRole;
using visor::draw::measure_text;
using visor::draw::MonoFont;
using visor::draw::TextLayout;
using visor::ui::draw_text;

// Hand-written in the exact shape visor.fontgen's font mode emits: same
// member names, same packing, same comments. Three glyphs with deliberate
// irregularities -- an advance wider than the bitmap (the one-pixel gap a
// strip cut bakes into its cells) and a five-wide CJK glyph that only a
// three-byte UTF-8 sequence can name -- so the case exercises the shape, not
// just a row of identical cells.
namespace assets::demo_font {
inline constexpr std::size_t kLineHeight = 6;
// NOLINTNEXTLINE(modernize-avoid-c-arrays) -- verbatim fontgen output shape.
inline constexpr std::uint8_t kBits[] = {
    0x80, // U+002c ',' row 0
    0x80, // U+002c ',' row 1
    0x60, // U+0041 'A' row 0
    0x90, // U+0041 'A' row 1
    0xf0, // U+0041 'A' row 2
    0x90, // U+0041 'A' row 3
    0x90, // U+0041 'A' row 4
    0xe0, // U+0042 'B' row 0
    0x90, // U+0042 'B' row 1
    0xe0, // U+0042 'B' row 2
    0x90, // U+0042 'B' row 3
    0xe0, // U+0042 'B' row 4
    0x20, // U+4e2d row 0
    0xd8, // U+4e2d row 1
    0xd8, // U+4e2d row 2
    0xf8, // U+4e2d row 3
    0x20, // U+4e2d row 4
};
// NOLINTNEXTLINE(modernize-avoid-c-arrays) -- verbatim fontgen output shape.
inline constexpr visor::draw::GlyphEntry kGlyphs[] = {
    {
        .codepoint = 0x2c,
        .width = 1,
        .height = 2,
        .byte_offset = 0,
        .advance = 2,
        .offset_x = 1,
        .offset_y = 4,
    },
    {
        .codepoint = 0x41,
        .width = 4,
        .height = 5,
        .byte_offset = 2,
        .advance = 5,
        .offset_x = 0,
        .offset_y = 0,
    },
    {
        .codepoint = 0x42,
        .width = 4,
        .height = 5,
        .byte_offset = 7,
        .advance = 5,
        .offset_x = 0,
        .offset_y = 0,
    },
    {
        .codepoint = 0x4e2d,
        .width = 5,
        .height = 5,
        .byte_offset = 12,
        .advance = 6,
        .offset_x = 0,
        .offset_y = 0,
    },
};
} // namespace assets::demo_font

constexpr MonoFont kDemoFont{
    .line_height = assets::demo_font::kLineHeight,
    .glyphs = assets::demo_font::kGlyphs,
    .bits = assets::demo_font::kBits,
};

// The generated header is the view's storage: members line up without
// repacking, and lookups work at compile time, where a consumer's own
// static_asserts would live.
static_assert(kDemoFont.glyph(0x41) != nullptr);
static_assert(kDemoFont.glyph(0x41)->advance == 5);
// Last entry (the binary search edge): a hit is proven by reading through
// it -- GCC reads a folded hit compared against null as always-true
// (-Waddress), and the deref says the same thing without the argument.
static_assert(kDemoFont.glyph(0x4e2d)->advance == 6);
// The miss gets a name first: comparing the call's result straight against
// nullptr trips the same warning on the inlined pointer arithmetic.
constexpr const visor::draw::GlyphEntry* kNoC = kDemoFont.glyph(0x43);
static_assert(kNoC == nullptr);
static_assert(kDemoFont.bitmap(*kDemoFont.glyph(0x4e2d)).pixel(2, 0));

// Measurement is constexpr for the same reason: "A" is advance 5 wide, not
// bitmap 4, and an empty string still occupies one line of the grid.
static_assert(measure_text(kDemoFont, "A", 1) == SizeI{.w = 5, .h = 6});
static_assert(measure_text(kDemoFont, "AB", 1) == SizeI{.w = 10, .h = 6});
static_assert(measure_text(kDemoFont, "", 1) == SizeI{.w = 0, .h = 6});

// The companion the chain points at: one 3-wide kana glyph the Latin font
// has no entry for, packed in the same generated shape. Its line height
// differs from the base's on purpose (5 against 6): the walk keeps the
// asked font's line grid even when a glyph comes from the companion, and
// the cases below pin that down.
namespace assets::kana_font {
inline constexpr std::size_t kLineHeight = 5;
// NOLINTNEXTLINE(modernize-avoid-c-arrays) -- verbatim fontgen output shape.
inline constexpr std::uint8_t kBits[] = {
    0xa0, // U+3053 'こ' row 0
    0x60, // U+3053 'こ' row 1
    0xc0, // U+3053 'こ' row 2
};
// NOLINTNEXTLINE(modernize-avoid-c-arrays) -- verbatim fontgen output shape.
inline constexpr visor::draw::GlyphEntry kGlyphs[] = {
    {
        .codepoint = 0x3053,
        .width = 3,
        .height = 3,
        .byte_offset = 0,
        .advance = 4,
        .offset_x = 0,
        .offset_y = 1,
    },
};
} // namespace assets::kana_font

constexpr MonoFont kKanaFont{
    .line_height = assets::kana_font::kLineHeight,
    .glyphs = assets::kana_font::kGlyphs,
    .bits = assets::kana_font::kBits,
};

// The demo font with the kana font hung beside it: the chain under test,
// held apart from kDemoFont so the standalone judgments keep their
// no-companion shape.
constexpr MonoFont kChainedFont{
    .line_height = assets::demo_font::kLineHeight,
    .glyphs = assets::demo_font::kGlyphs,
    .bits = assets::demo_font::kBits,
    .fallback = &kKanaFont,
};

// The chain is judgment at compile time too: a companion hit names the
// companion, a base hit keeps the base, and a miss down the whole chain
// leaves the owner untouched -- owner is written on a hit only.
static_assert([] {
    const MonoFont* owner = nullptr;
    const auto* const entry = kChainedFont.resolve(0x3053, &owner);
    return entry != nullptr && entry->advance == 4 && owner == &kKanaFont;
}());
static_assert([] {
    const MonoFont* owner = &kKanaFont;
    return kChainedFont.resolve(0x41, &owner) != nullptr && owner == &kChainedFont;
}());
static_assert([] {
    const MonoFont* owner = &kKanaFont;
    return kChainedFont.resolve(0x5a, &owner) == nullptr && owner == &kKanaFont;
}());

void glyph_lookup_finds_and_misses() {
    VISOR_CHECK_EQ(kDemoFont.glyph(0x42)->advance, std::size_t{5});
    VISOR_CHECK_EQ(kDemoFont.glyph(0x4e2d)->width, std::size_t{5});
    const visor::draw::GlyphEntry* const nobody = nullptr;
    VISOR_CHECK_EQ(kDemoFont.glyph(0x5a), nobody); // 'Z' is not in this font
}

void bitmap_view_reads_glyph_bits() {
    const auto* const glyph = kDemoFont.glyph(0x4e2d);
    VISOR_CHECK(glyph != nullptr);
    const auto view = kDemoFont.bitmap(*glyph);
    VISOR_CHECK(view.pixel(2, 0)); // row 0's single stroke
    VISOR_CHECK(view.pixel(0, 1)); // row 1 lights all but the center column
    VISOR_CHECK(view.pixel(4, 1));
    VISOR_CHECK(!view.pixel(2, 1));
    VISOR_CHECK(view.pixel(2, 4));
    VISOR_CHECK(!view.pixel(5, 0)); // out of range reads as dark
}

void measure_reports_pen_end_not_ink_extent() {
    // Width is where the pen stops after the last glyph, so the one-pixel
    // gap an advance carries past the bitmap counts; a font whose advances
    // equalled its bitmap widths would measure "AB" at 8, not 10.
    VISOR_CHECK_EQ(measure_text(kDemoFont, "A", 1), (SizeI{.w = 5, .h = 6}));
    VISOR_CHECK_EQ(measure_text(kDemoFont, "AB", 1), (SizeI{.w = 10, .h = 6}));
    VISOR_CHECK_EQ(measure_text(kDemoFont, "A\xe4\xb8\xad", 1), (SizeI{.w = 11, .h = 6}));
}

void measure_counts_the_line_grid() {
    // Height is line_count * line_height, every newline included; the empty
    // string is one empty line, and a lone newline makes two of them.
    VISOR_CHECK_EQ(measure_text(kDemoFont, "A\nB", 1), (SizeI{.w = 5, .h = 12}));
    VISOR_CHECK_EQ(measure_text(kDemoFont, "\n", 1), (SizeI{.w = 0, .h = 12}));
    VISOR_CHECK_EQ(measure_text(kDemoFont, "", 1), (SizeI{.w = 0, .h = 6}));
}

void measure_skips_missing_glyphs() {
    // 'Z' has no glyph here and an invalid byte decodes to U+FFFD, which has
    // none either: both are skipped without ink and without advance.
    VISOR_CHECK_EQ(measure_text(kDemoFont, "AZ", 1), (SizeI{.w = 5, .h = 6}));
    VISOR_CHECK_EQ(measure_text(kDemoFont,
                                "\x80"
                                "A",
                                1),
                   (SizeI{.w = 5, .h = 6}));
}

void measure_scales_and_clamps() {
    VISOR_CHECK_EQ(measure_text(kDemoFont, "A\xe4\xb8\xad", 2), (SizeI{.w = 22, .h = 12}));
    VISOR_CHECK_EQ(measure_text(kDemoFont, "AB", 0), (SizeI{.w = 10, .h = 6})); // clamps to 1
}

void layout_places_glyphs_on_the_line_grid() {
    TextLayout layout{kDemoFont, "A\n\xe4\xb8\xad", 1};
    const auto first = layout.next();
    if (!first.has_value()) {
        VISOR_CHECK(false); // the walk owes a placement for A
        return;
    }
    VISOR_CHECK_EQ(first->pos, (PointI{0, 0}));
    VISOR_CHECK_EQ(first->glyph->codepoint, std::uint32_t{0x41});
    VISOR_CHECK_EQ(layout.pen_x(), 5); // the pen sits past A's advance
    const auto second = layout.next();
    if (!second.has_value()) {
        VISOR_CHECK(false); // and one more for the CJK glyph after the newline
        return;
    }
    VISOR_CHECK_EQ(second->pos, (PointI{0, 6})); // newline moved to the line grid
    VISOR_CHECK_EQ(second->glyph->codepoint, std::uint32_t{0x4e2d});
    VISOR_CHECK_EQ(layout.pen_x(), 6);
    VISOR_CHECK(!layout.next().has_value());
    VISOR_CHECK_EQ(layout.line_count(), std::size_t{2});

    TextLayout same_line{kDemoFont, "A\xe4\xb8\xad", 1};
    VISOR_CHECK(same_line.next().has_value());
    const auto after_wide = same_line.next();
    if (!after_wide.has_value()) {
        VISOR_CHECK(false); // same walk, second glyph on the same line
        return;
    }
    VISOR_CHECK_EQ(after_wide->pos, (PointI{5, 0})); // pen after A's advance
    VISOR_CHECK_EQ(same_line.line_count(), std::size_t{1});
}

void draw_text_paints_each_glyph_at_its_pen() {
    Canvas<SizeI{.w = 24, .h = 16}> canvas;
    canvas.set_clear(false);
    const visor::ui::CanvasPainter painter{canvas};
    draw_text(painter, PointI{3, 2}, kDemoFont, "AB", ColorRole::Foreground, 1);
    // A's row 0 is 0x60: x1 and x2 lit, so at origin (3,2) the pair (4,2)
    // and (5,2) carries ink and the cell's own first column stays dark.
    VISOR_CHECK(canvas.get(PointI{4, 2}) == true);
    VISOR_CHECK(canvas.get(PointI{5, 2}) == true);
    VISOR_CHECK(canvas.get(PointI{3, 2}) == false);
    // A's row 2 is the full 0xf0 bar.
    for (int x = 3; x < 7; ++x) {
        VISOR_CHECK(canvas.get(PointI{x, 4}) == true);
    }
    // B starts at the pen past A: x = 3 + 5 = 8. Row 0 is 0xe0, three lit.
    VISOR_CHECK(canvas.get(PointI{8, 2}) == true);
    VISOR_CHECK(canvas.get(PointI{10, 2}) == true);
    VISOR_CHECK(canvas.get(PointI{11, 2}) == false);
    // B's row 1 is 0x90: columns 0 and 3 of the glyph.
    VISOR_CHECK(canvas.get(PointI{8, 3}) == true);
    VISOR_CHECK(canvas.get(PointI{11, 3}) == true);
    VISOR_CHECK(canvas.get(PointI{9, 3}) == false);
}

void draw_text_advances_lines_on_newline() {
    Canvas<SizeI{.w = 24, .h = 16}> canvas;
    canvas.set_clear(false);
    const visor::ui::CanvasPainter painter{canvas};
    draw_text(painter, PointI{0, 0}, kDemoFont, "A\nB", ColorRole::Foreground, 1);
    // B sits on the second line, six rows down: line_height 6 from origin 0.
    VISOR_CHECK(canvas.get(PointI{0, 6}) == true);
    VISOR_CHECK(canvas.get(PointI{2, 6}) == true);
    VISOR_CHECK(canvas.get(PointI{3, 6}) == false);
    // Nothing from B leaked back into the first line's tail columns.
    VISOR_CHECK(canvas.get(PointI{4, 6}) == false);
}

void draw_text_scales_blocks() {
    Canvas<SizeI{.w = 16, .h = 16}> canvas;
    canvas.set_clear(false);
    const visor::ui::CanvasPainter painter{canvas};
    draw_text(painter, PointI{0, 0}, kDemoFont, "A", ColorRole::Foreground, 2);
    // A's row 0 lights x1: a 2x2 block at (2,0). Row 2 lights x0: block at (0,4).
    VISOR_CHECK(canvas.get(PointI{2, 0}) == true);
    VISOR_CHECK(canvas.get(PointI{3, 1}) == true);
    VISOR_CHECK(canvas.get(PointI{0, 4}) == true);
    VISOR_CHECK(canvas.get(PointI{1, 5}) == true);
    VISOR_CHECK(canvas.get(PointI{0, 0}) == false);
    VISOR_CHECK(canvas.get(PointI{1, 1}) == false); // A's (1,1) is dark at 0x90
}

void draw_text_matches_strip_replay() {
    // The same text painted once whole and once strip-by-strip: a glyph
    // straddling a strip boundary is replayed across strips, and the frames
    // must agree pixel for pixel.
    const auto paint_scene = [](const auto& painter) {
        draw_text(painter, PointI{1, 1}, kDemoFont, "A\n\xe4\xb8\xad", ColorRole::Foreground, 1);
    };
    Canvas<SizeI{.w = 24, .h = 16}> whole;
    whole.set_clear(false);
    paint_scene(visor::ui::CanvasPainter<Canvas<SizeI{.w = 24, .h = 16}>>{whole});

    Canvas<SizeI{.w = 24, .h = 16}> replayed;
    replayed.set_clear(false);
    for (int top = 0; top < 16; top += 6) {
        const int height = top + 6 <= 16 ? 6 : 16 - top;
        const RectI window{.pos = PointI{0, top}, .size = SizeI{.w = 24, .h = height}};
        if (height == 6) {
            Canvas<SizeI{.w = 24, .h = 6}> strip;
            strip.set_clear(false);
            paint_scene(visor::ui::CanvasPainter<Canvas<SizeI{.w = 24, .h = 6}>>{strip, window});
            for (int y = 0; y < 6; ++y) {
                for (int x = 0; x < 24; ++x) {
                    static_cast<void>(replayed.set(PointI{x, top + y}, strip.get(PointI{x, y})));
                }
            }
        } else {
            Canvas<SizeI{.w = 24, .h = 4}> strip;
            strip.set_clear(false);
            paint_scene(visor::ui::CanvasPainter<Canvas<SizeI{.w = 24, .h = 4}>>{strip, window});
            for (int y = 0; y < 4; ++y) {
                for (int x = 0; x < 24; ++x) {
                    static_cast<void>(replayed.set(PointI{x, top + y}, strip.get(PointI{x, y})));
                }
            }
        }
    }
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 24; ++x) {
            VISOR_CHECK(whole.get(PointI{x, y}) == replayed.get(PointI{x, y}));
        }
    }
}

void draw_text_skips_invalid_bytes() {
    Canvas<SizeI{.w = 24, .h = 16}> canvas;
    canvas.set_clear(false);
    const visor::ui::CanvasPainter painter{canvas};
    draw_text(painter, PointI{0, 0}, kDemoFont,
              "\x80"
              "A",
              ColorRole::Foreground, 1);
    // Only A painted, at the origin: the stray byte left neither ink nor gap.
    VISOR_CHECK(canvas.get(PointI{1, 0}) == true);
    VISOR_CHECK(canvas.get(PointI{0, 0}) == false);
    VISOR_CHECK(canvas.get(PointI{5, 0}) == false);
}

void proportional_offsets_hang_below_the_line_top() {
    // The comma is the BDF-shaped glyph: one pixel wide, hanging two rows
    // into the line (offset_y 4 of a 6-row line), pushed a pixel right of
    // the pen (offset_x 1), advancing its own two pixels. Measurement and
    // placement both have to honour offsets that are not zero and an advance
    // that is not the bitmap width.
    VISOR_CHECK_EQ(measure_text(kDemoFont, ",", 1), (SizeI{.w = 2, .h = 6}));
    VISOR_CHECK_EQ(measure_text(kDemoFont, "A,", 1), (SizeI{.w = 7, .h = 6}));
    Canvas<SizeI{.w = 24, .h = 16}> canvas;
    canvas.set_clear(false);
    const visor::ui::CanvasPainter painter{canvas};
    draw_text(painter, PointI{0, 0}, kDemoFont, "A,", ColorRole::Foreground, 1);
    // The comma paints at pen 5 plus its offset_x: column 6, rows 4 and 5.
    VISOR_CHECK(canvas.get(PointI{6, 4}) == true);
    VISOR_CHECK(canvas.get(PointI{6, 5}) == true);
    VISOR_CHECK(canvas.get(PointI{5, 4}) == false); // offset_x pushed it right
    VISOR_CHECK(canvas.get(PointI{6, 3}) == false); // offset_y held it down
    VISOR_CHECK(canvas.get(PointI{7, 4}) == false); // one pixel wide, no more
}

void resolve_walks_the_chain_and_names_the_owner() {
    // The runtime face of the compile-time judgments above, at the walk's
    // own level: a companion hit names the companion...
    const MonoFont* owner = nullptr;
    const auto* const kana = kChainedFont.resolve(0x3053, &owner);
    VISOR_CHECK(kana != nullptr);
    VISOR_CHECK_EQ(owner, &kKanaFont);
    VISOR_CHECK_EQ(kana->advance, std::size_t{4});
    // ...the base hit keeps the base even with a stale owner in hand...
    owner = &kKanaFont;
    const auto* const latin = kChainedFont.resolve(0x41, &owner);
    VISOR_CHECK(latin != nullptr);
    VISOR_CHECK_EQ(latin->codepoint, std::uint32_t{0x41});
    VISOR_CHECK_EQ(owner, &kChainedFont);
    // ...a miss down the whole chain stays a miss and writes nothing...
    owner = &kKanaFont;
    VISOR_CHECK(kChainedFont.resolve(0x5a, &owner) == nullptr); // 'Z' lives nowhere on the chain
    VISOR_CHECK_EQ(owner, &kKanaFont);
    // ...and the owner out-param is optional, the standalone shape's call.
    VISOR_CHECK(kDemoFont.resolve(0x41, nullptr) != nullptr);
    VISOR_CHECK(kDemoFont.resolve(0x5a, nullptr) == nullptr);
}

void layout_carries_the_owning_font_through_placement() {
    TextLayout layout{kChainedFont, "A\xe3\x81\x93", 1};
    const auto base = layout.next();
    if (!base.has_value()) {
        VISOR_CHECK(false); // the walk owes a placement for A
        return;
    }
    VISOR_CHECK_EQ(base->font, &kChainedFont); // the base served its own glyph
    VISOR_CHECK_EQ(base->pos, (PointI{0, 0}));
    const auto kana = layout.next();
    if (!kana.has_value()) {
        VISOR_CHECK(false); // and one more, served by the companion
        return;
    }
    VISOR_CHECK_EQ(kana->font, &kKanaFont); // the companion supplied this glyph
    VISOR_CHECK_EQ(kana->glyph->codepoint, std::uint32_t{0x3053});
    VISOR_CHECK_EQ(kana->pos, (PointI{5, 1})); // pen past A; offset_y rides the base's grid
    VISOR_CHECK_EQ(layout.pen_x(), 9);         // the companion's advance moved the pen
    VISOR_CHECK(!layout.next().has_value());
}

void measure_counts_the_chain_not_just_the_base() {
    // Without the companion the kana codepoint is skipped outright and the
    // line measures empty; with it, the companion's advance counts.
    VISOR_CHECK_EQ(measure_text(kDemoFont, "\xe3\x81\x93", 1), (SizeI{.w = 0, .h = 6}));
    VISOR_CHECK_EQ(measure_text(kChainedFont, "\xe3\x81\x93", 1), (SizeI{.w = 4, .h = 6}));
    // The line grid still rides the asked font: height is the base's 6,
    // never the companion's 5.
    VISOR_CHECK_EQ(measure_text(kChainedFont, "A\xe3\x81\x93", 1), (SizeI{.w = 9, .h = 6}));
}

void draw_text_paints_the_companion_glyph_from_its_owner() {
    // The end-to-end face of the chain: draw_text blits with the owner the
    // placement names, so the kana's rows come from the companion's bits
    // while the pen and the line grid stay the base font's business.
    Canvas<SizeI{.w = 16, .h = 8}> canvas;
    canvas.set_clear(false);
    const visor::ui::CanvasPainter painter{canvas};
    draw_text(painter, PointI{2, 1}, kChainedFont, "A\xe3\x81\x93", ColorRole::Foreground, 1);
    // A lands from the base at the pen (2,1): its row 0 is 0x60, so canvas
    // (3,1) and (4,1) carry ink and the cell's own column stays dark.
    VISOR_CHECK(canvas.get(PointI{3, 1}) == true);
    VISOR_CHECK(canvas.get(PointI{4, 1}) == true);
    VISOR_CHECK(canvas.get(PointI{2, 1}) == false);
    // The kana lands at canvas x = 2 + 5 = 7, y = 1 + offset_y 1 = 2.
    // Companion row 0 (0xa0) lights glyph columns 0 and 2.
    VISOR_CHECK(canvas.get(PointI{7, 2}) == true);
    VISOR_CHECK(canvas.get(PointI{8, 2}) == false);
    VISOR_CHECK(canvas.get(PointI{9, 2}) == true);
    // Row 1 (0x60) lights columns 1 and 2; column 0 stays dark.
    VISOR_CHECK(canvas.get(PointI{7, 3}) == false);
    VISOR_CHECK(canvas.get(PointI{8, 3}) == true);
    VISOR_CHECK(canvas.get(PointI{9, 3}) == true);
    // Row 2 (0xc0) lights columns 0 and 1.
    VISOR_CHECK(canvas.get(PointI{7, 4}) == true);
    VISOR_CHECK(canvas.get(PointI{8, 4}) == true);
    VISOR_CHECK(canvas.get(PointI{9, 4}) == false);
}

} // namespace

// NOLINTNEXTLINE(misc-use-internal-linkage) -- registry entry, called from main.cpp.
void run_font_tests() {
    glyph_lookup_finds_and_misses();
    bitmap_view_reads_glyph_bits();
    measure_reports_pen_end_not_ink_extent();
    measure_counts_the_line_grid();
    measure_skips_missing_glyphs();
    measure_scales_and_clamps();
    layout_places_glyphs_on_the_line_grid();
    draw_text_paints_each_glyph_at_its_pen();
    draw_text_advances_lines_on_newline();
    draw_text_scales_blocks();
    draw_text_matches_strip_replay();
    draw_text_skips_invalid_bytes();
    proportional_offsets_hang_below_the_line_top();
    resolve_walks_the_chain_and_names_the_owner();
    layout_carries_the_owning_font_through_placement();
    measure_counts_the_chain_not_just_the_base();
    draw_text_paints_the_companion_glyph_from_its_owner();
}
