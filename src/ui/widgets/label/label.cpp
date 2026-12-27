#include "visor/ui/widgets/label/label.hpp"

#include <string_view>
#include <utility>
#include <variant>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/base/text/database_text.hpp"
#include "visor/ui/widgets/base/text/text_content.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

Label::Label(base::PointI origin, std::string_view text, canvas::ColorRole role) noexcept
    : Widget{{.pos = origin, .size = {}}},
      storage_{base::try_make_host<detail::DatabaseText>(*this, text, role)},
      content_{std::get<base::HostPtr<detail::DatabaseText>>(storage_).get()} {
    if (valid()) {
        resize_to_text(content_->size());
    }
}

Label::Label(base::PointI origin, std::string_view text, const draw::MonoFont& font,
             canvas::ColorRole role, int scale) noexcept
    : Widget{base::RectI{.pos = origin, .size = draw::measure_text(font, text, scale)}},
      storage_{std::in_place_type<detail::BitmapText>, text, font, role, scale},
      content_{&std::get<detail::BitmapText>(storage_)} {}

Label::Label(const FontDatabase& fonts, base::PointI origin, std::string_view text, Font font,
             canvas::ColorRole role) noexcept
    : Widget{{.pos = origin, .size = {}}},
      storage_{base::try_make_host<detail::DatabaseText>(fonts, text, std::move(font), role)},
      content_{std::get<base::HostPtr<detail::DatabaseText>>(storage_).get()} {
    if (valid()) {
        resize_to_text(content_->size());
    }
}

Label::~Label() = default;

bool Label::set_font(Font font) noexcept {
    return valid() && apply_text_update(content_->set_font(std::move(font)));
}

bool Label::set_device_scale(double scale) noexcept {
    return valid() && apply_text_update(content_->set_device_scale(scale));
}

bool Label::apply_text_update(detail::TextUpdate update) noexcept {
    if (update == detail::TextUpdate::Changed) {
        resize_to_text(content_->size());
    }
    return update != detail::TextUpdate::Unsupported;
}

bool Label::valid() const noexcept {
    return content_ != nullptr && content_->valid();
}

bool Label::set_text(std::string_view text) noexcept {
    if (content_ == nullptr) {
        return false;
    }
    if (valid() && text == this->text()) {
        // Even equal bytes may be a new borrow with a different lifetime.
        return !std::holds_alternative<detail::BitmapText>(storage_) || content_->set_text(text);
    }
    if (!content_->set_text(text)) {
        return false;
    }
    resize_to_text(content_->size());
    return true;
}

std::string_view Label::text() const noexcept {
    return content_ == nullptr ? std::string_view{} : content_->text();
}

void Label::resize_to_text(base::SizeI size) noexcept {
    set_bounds({.pos = bounds().pos, .size = size});
    invalidate(bounds());
}

void Label::on_draw(const Painter& painter) const noexcept {
    if (valid()) {
        content_->draw(painter, bounds().pos);
    }
}

} // namespace visor::ui
