#include "visor/ui/widgets/base/text/text_content.hpp"

#include <string_view>
#include <utility>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/application.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/layout/text_layout.hpp"
#include "visor/ui/painter.hpp"
#include "visor/ui/text.hpp"
#include "visor/ui/widgets/base/text/database_text.hpp"
#include "visor/ui/widgets/label/label.hpp"

namespace visor::ui::detail {

BitmapText::BitmapText(std::string_view text, const draw::MonoFont& font, canvas::ColorRole role,
                       int scale) noexcept
    : text_{text}, font_{font}, role_{role}, scale_{scale} {}

std::string_view BitmapText::text() const noexcept {
    return text_;
}

base::SizeI BitmapText::size() const noexcept {
    return draw::measure_text(font_, text_, scale_);
}

void BitmapText::draw(const Painter& painter, base::PointI origin) const noexcept {
    draw_text(painter, origin, font_, text_, role_, scale_);
}

void BitmapText::set_text(std::string_view text) noexcept {
    text_ = text;
}

TextUpdate BitmapText::set_font(Font /*font*/) noexcept {
    return TextUpdate::Unsupported;
}

TextUpdate BitmapText::set_device_scale(double /*scale*/) noexcept {
    return TextUpdate::Unsupported;
}

DatabaseText::DatabaseText(const FontDatabase& database, std::string_view utf8, Font request,
                           canvas::ColorRole role) noexcept
    : fonts_{database}, text_{utf8}, font_{std::move(request)}, role_{role},
      layout_{fonts_, font_, text_} {}

DatabaseText::DatabaseText(Label& owner, std::string_view utf8, canvas::ColorRole role) noexcept
    : DatabaseText{Application::instance().font_database(), utf8, Application::default_font(),
                   role} {
    auto& app = Application::instance();
    owner_ = &owner;
    next_ = app.labels_;
    if (next_ != nullptr) {
        next_->prev_ = this;
    }
    app.labels_ = this;
}

DatabaseText::~DatabaseText() {
    leave_defaults();
}

void DatabaseText::leave_defaults() noexcept {
    if (owner_ == nullptr) {
        return;
    }
    if (prev_ != nullptr) {
        prev_->next_ = next_;
    } else {
        Application::instance().labels_ = next_;
    }
    if (next_ != nullptr) {
        next_->prev_ = prev_;
    }
    owner_ = nullptr;
}

void DatabaseText::apply_default_font(const Font& font) noexcept {
    font_ = font;
    relayout();
    owner_->resize_to_text(size());
}

std::string_view DatabaseText::text() const noexcept {
    return text_;
}

base::SizeI DatabaseText::size() const noexcept {
    return layout_.bounds().size;
}

void DatabaseText::draw(const Painter& painter, base::PointI origin) const noexcept {
    const auto offset = layout_.bounds().pos;
    layout_.draw(painter, {origin.x - offset.x, origin.y - offset.y}, role_);
}

void DatabaseText::set_text(std::string_view text) noexcept {
    text_ = text;
    relayout();
}

TextUpdate DatabaseText::set_font(Font font) noexcept {
    leave_defaults();
    font_ = std::move(font);
    relayout();
    return TextUpdate::Changed;
}

TextUpdate DatabaseText::set_device_scale(double scale) noexcept {
    if (device_scale_ == scale) {
        return TextUpdate::Unchanged;
    }
    device_scale_ = scale;
    relayout();
    return TextUpdate::Changed;
}

void DatabaseText::relayout() noexcept {
    layout_ = TextLayout{fonts_, font_, text_, device_scale_};
}

} // namespace visor::ui::detail
