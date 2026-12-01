#include "visor/desktop/text_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

#include "font_backend.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/base/text/utf8.hpp"
#include "visor/canvas/color.hpp"
#include "visor/desktop/font.hpp"
#include "visor/ui/painter.hpp"

namespace visor::desktop {
namespace {

[[nodiscard]] unsigned physical_pixels(int size, double scale) noexcept {
    constexpr auto max_pixel_size = std::numeric_limits<std::uint16_t>::max();
    if (!std::isfinite(scale) || scale <= 0) {
        scale = 1.0;
    }
    const auto pixels = std::max(1, size) * scale;
    return static_cast<unsigned>(
        std::round(std::clamp(pixels, 1.0, static_cast<double>(max_pixel_size))));
}

[[nodiscard]] int round_pixels(std::int64_t units) noexcept {
    const auto half = units < 0 ? -(kUnitsPerPixel / 2) : kUnitsPerPixel / 2;
    return static_cast<int>((units + half) / kUnitsPerPixel);
}

} // namespace

TextLayout::TextLayout(const FontDatabase& fonts, const Font& font, std::string_view text,
                       double device_scale) noexcept
    : fonts_{fonts.impl_}, pixel_size_{physical_pixels(font.pixel_size, device_scale)} {
    const auto faces = fonts_->resolve(font);
    if (faces.empty()) {
        return;
    }

    FontDatabase::Impl::LineMetrics line{};
    for (const auto face : faces) {
        const auto metrics = fonts_->line_metrics(face, pixel_size_);
        line.ascent = std::max(line.ascent, metrics.ascent);
        line.below_baseline = std::max(line.below_baseline, metrics.below_baseline);
    }
    const int line_height = line.ascent + line.below_baseline;
    advance_size_.h = line_height;

    struct Selection {
        std::size_t face;
        std::uint32_t glyph;
        FontDatabase::Impl::GlyphMetrics metrics;
    };
    const auto resolve = [this, &faces](std::uint32_t codepoint) -> std::optional<Selection> {
        for (const auto face : faces) {
            const auto glyph = fonts_->glyph_index(face, codepoint);
            if (glyph != 0) {
                if (const auto metrics =
                        fonts_->metrics({.face = face, .pixels = pixel_size_, .glyph = glyph})) {
                    return Selection{.face = face, .glyph = glyph, .metrics = *metrics};
                }
            }
        }
        return std::nullopt;
    };

    std::int64_t pen = 0;
    int baseline = line.ascent;
    bool new_line = true;
    std::size_t offset = 0;
    while (true) {
        const auto start = offset;
        const auto codepoint = base::text::decode_utf8_next(text, offset);
        if (!codepoint) {
            break;
        }
        if (codepoint == '\n' || codepoint == '\r') {
            if (codepoint == '\r' && offset < text.size() && text[offset] == '\n') {
                ++offset;
            }
            pen = 0;
            baseline += line_height;
            advance_size_.h += line_height;
            new_line = true;
            continue;
        }
        auto selected = resolve(*codepoint);
        if (!selected && codepoint != base::text::kReplacementCodePoint) {
            selected = resolve(base::text::kReplacementCodePoint);
        }
        if (!selected) {
            const auto primary = faces.front();
            const auto missing =
                fonts_->metrics({.face = primary, .pixels = pixel_size_, .glyph = 0});
            if (!missing) {
                continue;
            }
            selected = Selection{.face = primary, .glyph = 0, .metrics = *missing};
        }

        if (new_line || runs_.back().face_ != selected->face) {
            auto& run = runs_.emplace_back();
            run.face_ = selected->face;
            run.family_ = fonts_->family(selected->face);
            new_line = false;
        }
        const base::PointI position{round_pixels(pen), baseline};
        runs_.back().glyphs_.push_back(
            {.id = selected->glyph, .position = position, .text_offset = start});
        pen += selected->metrics.advance_26_6;
        const auto advance = (pen / kUnitsPerPixel) + (pen % kUnitsPerPixel > 0 ? 1 : 0);
        advance_size_.w = std::max(advance_size_.w, static_cast<int>(advance));

        auto ink = selected->metrics.ink;
        if (!ink.is_empty()) {
            ink.pos.x += position.x;
            ink.pos.y += position.y;
            ink_bounds_ = ink_bounds_.is_empty() ? ink : base::bounding_box(ink_bounds_, ink);
        }
    }
}

base::RectI TextLayout::bounds() const noexcept {
    const base::RectI advance{.pos = {}, .size = advance_size_};
    return ink_bounds_.is_empty() ? advance : base::bounding_box(advance, ink_bounds_);
}

void TextLayout::draw(const ui::Painter& painter, base::PointI origin,
                      canvas::ColorRole role) const noexcept {
    for (const auto& run : runs_) {
        for (const auto& glyph : run.glyphs_) {
            if (const auto raster =
                    fonts_->raster({.face = run.face_, .pixels = pixel_size_, .glyph = glyph.id})) {
                const base::PointI at{origin.x + glyph.position.x + raster->offset.x,
                                      origin.y + glyph.position.y + raster->offset.y};
                painter.draw_coverage(at, raster->mask, role);
            }
        }
    }
}

} // namespace visor::desktop
