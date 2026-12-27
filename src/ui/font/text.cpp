#include "visor/ui/font/text.hpp"
#include "visor/base/geometry/rect.hpp"

#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/clipped_painter.hpp"
#include "visor/ui/painter/painter.hpp"

namespace visor::ui {
namespace {

// The walk lives once per shape and stays color-agnostic: a ColorRole and
// an Ink both pass straight through to the painter's overloaded verbs, so
// the twin public functions below share every placement decision.
template <typename Color>
void text_walk(const Painter& painter, base::PointI at, const draw::MonoFont& font,
               std::string_view utf8, Color color, int scale) noexcept {
    draw::TextLayout layout{font, utf8, scale};
    while (const auto placement = layout.next()) {
        const draw::PixelSource source{placement->font->bitmap(*placement->glyph)};
        painter.draw_pixels(at + placement->pos, source, color, draw::TextLayout::clamped(scale));
    }
}

} // namespace

void draw_text(const Painter& painter, base::PointI at, const draw::MonoFont& font,
               std::string_view utf8, canvas::ColorRole role, int scale) noexcept {
    text_walk(painter, at, font, utf8, role, scale);
}

void draw_text(const Painter& painter, base::PointI at, const draw::MonoFont& font,
               std::string_view utf8, canvas::Ink ink, int scale) noexcept {
    text_walk(painter, at, font, utf8, ink, scale);
}

void draw_text_clipped(const Painter& painter, base::RectI clip, base::PointI at,
                       const draw::MonoFont& font, std::string_view utf8, canvas::ColorRole role,
                       int scale) noexcept {
    text_walk(ClippedPainter{painter, clip}, at, font, utf8, role, scale);
}

void draw_text_clipped(const Painter& painter, base::RectI clip, base::PointI at,
                       const draw::MonoFont& font, std::string_view utf8, canvas::Ink ink,
                       int scale) noexcept {
    text_walk(ClippedPainter{painter, clip}, at, font, utf8, ink, scale);
}

} // namespace visor::ui
