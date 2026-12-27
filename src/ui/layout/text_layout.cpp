#include "visor/ui/layout/text_layout.hpp"

#include <algorithm>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/font/text.hpp"

namespace visor::ui {

TextLayout::TextLayout(const FontDatabase& fonts, const Font& font, std::string_view text,
                       double device_scale) noexcept {
    layout_outline(fonts, font, text, device_scale);
    if (!fonts_ && fonts.bitmap_fallback_ != nullptr) {
        layout_bitmap(*fonts.bitmap_fallback_, text, 1);
    }
}

TextLayout::TextLayout(const draw::MonoFont& font, std::string_view text, int scale) noexcept {
    layout_bitmap(font, text, scale);
}

void TextLayout::layout_bitmap(const draw::MonoFont& font, std::string_view text,
                               int scale) noexcept {
    bitmap_ = BitmapText{.font = &font, .text = text, .scale = scale};
    draw::TextLayout cursor{font, text, scale};
    const int factor = draw::TextLayout::clamped(scale);
    while (const auto placement = cursor.next()) {
        advance_size_.w = std::max(advance_size_.w, cursor.pen_x());
        const base::RectI glyph{
            .pos = placement->pos,
            .size =
                {
                    .w = static_cast<int>(placement->glyph->width) * factor,
                    .h = static_cast<int>(placement->glyph->height) * factor,
                },
        };
        if (!glyph.is_empty()) {
            ink_bounds_ = ink_bounds_.is_empty() ? glyph : base::bounding_box(ink_bounds_, glyph);
        }
    }
    advance_size_.h = static_cast<int>(cursor.line_count() * font.line_height) * factor;
}

base::RectI TextLayout::bounds() const noexcept {
    const base::RectI advance{.pos = {}, .size = advance_size_};
    return ink_bounds_.is_empty() ? advance : base::bounding_box(advance, ink_bounds_);
}

void TextLayout::draw(const Painter& painter, base::PointI origin,
                      canvas::ColorRole role) const noexcept {
    if (bitmap_) {
        draw_text(painter, origin, *bitmap_->font, bitmap_->text, role, bitmap_->scale);
    } else if (fonts_) {
        draw_outline(painter, origin, role);
    }
}

} // namespace visor::ui
