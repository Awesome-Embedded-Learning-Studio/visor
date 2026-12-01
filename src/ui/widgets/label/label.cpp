#include "visor/ui/widgets/label/label.hpp"

#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/painter.hpp"
#include "visor/ui/text.hpp"
#include "visor/ui/widgets/widget.hpp"

#ifdef VISOR_HAS_DESKTOP_FONTS
#    include <utility>
#    include <variant>

#    include "visor/desktop/font.hpp"
#    include "visor/desktop/text_layout.hpp"
#endif

namespace visor::ui {

// TODO: 这个地方用宏写就是纯胡扯，要改

Label::Label(base::PointI origin, std::string_view text, const draw::MonoFont& font,
             canvas::ColorRole role, int scale) noexcept
    : Widget{base::RectI{.pos = origin, .size = draw::measure_text(font, text, scale)}},
      content_{BitmapText{.text = text, .font = font, .role = role, .scale = scale}} {}

#ifdef VISOR_HAS_DESKTOP_FONTS
Label::DesktopText::DesktopText(const desktop::FontDatabase& database, std::string_view utf8,
                                desktop::Font request, canvas::ColorRole color) noexcept
    : fonts{database}, text{utf8}, font{std::move(request)}, role{color},
      layout{fonts, font, text} {}

Label::Label(const desktop::FontDatabase& fonts, base::PointI origin, std::string_view text,
             desktop::Font font, canvas::ColorRole role) noexcept
    : Widget{{.pos = origin, .size = {}}},
      content_{std::in_place_type<DesktopText>, fonts, text, std::move(font), role} {
    resize_to_text(std::get<DesktopText>(content_).layout.bounds().size);
}

void Label::set_font(desktop::Font font) noexcept {
    if (auto* outline = std::get_if<DesktopText>(&content_)) {
        outline->font = std::move(font);
        relayout(*outline);
    }
}

void Label::set_device_scale(double scale) noexcept {
    if (auto* outline = std::get_if<DesktopText>(&content_);
        outline != nullptr && outline->device_scale != scale) {
        outline->device_scale = scale;
        relayout(*outline);
    }
}

void Label::relayout(DesktopText& content) noexcept {
    content.layout =
        desktop::TextLayout{content.fonts, content.font, content.text, content.device_scale};
    resize_to_text(content.layout.bounds().size);
}
#endif

void Label::set_text(std::string_view text) noexcept {
    if (text == this->text()) {
        return; // Same words, same box, no debt.
    }
#ifdef VISOR_HAS_DESKTOP_FONTS
    if (auto* outline = std::get_if<DesktopText>(&content_)) {
        outline->text = text;
        relayout(*outline);
        return;
    }
    auto& bitmap = std::get<BitmapText>(content_);
#else
    auto& bitmap = content_;
#endif
    bitmap.text = text;
    resize_to_text(draw::measure_text(bitmap.font, bitmap.text, bitmap.scale));
}

std::string_view Label::text() const noexcept {
#ifdef VISOR_HAS_DESKTOP_FONTS
    if (const auto* outline = std::get_if<DesktopText>(&content_)) {
        return outline->text;
    }
    return std::get<BitmapText>(content_).text;
#else
    return content_.text;
#endif
}

void Label::resize_to_text(base::SizeI size) noexcept {
    set_bounds({.pos = bounds().pos, .size = size});
    invalidate(bounds());
}

void Label::on_draw(const Painter& painter) const noexcept {
    const auto origin = bounds().pos;
#ifdef VISOR_HAS_DESKTOP_FONTS
    if (const auto* outline = std::get_if<DesktopText>(&content_)) {
        const auto offset = outline->layout.bounds().pos;
        outline->layout.draw(painter, {origin.x - offset.x, origin.y - offset.y}, outline->role);
        return;
    }
    const auto& bitmap = std::get<BitmapText>(content_);
#else
    const auto& bitmap = content_;
#endif
    draw_text(painter, origin, bitmap.font, bitmap.text, bitmap.role, bitmap.scale);
}

} // namespace visor::ui
