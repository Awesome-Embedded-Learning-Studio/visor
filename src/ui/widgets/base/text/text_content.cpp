#include "visor/ui/widgets/base/text/text_content.hpp"

#include <string>
#include <string_view>
#include <utility>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/layout/text_layout.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/runtime/application.hpp"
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

bool BitmapText::set_text(std::string_view text) noexcept {
    text_ = text;
    return true;
}

TextUpdate BitmapText::set_font(Font /*font*/) noexcept {
    return TextUpdate::Unsupported;
}

TextUpdate BitmapText::set_device_scale(double /*scale*/) noexcept {
    return TextUpdate::Unsupported;
}

DatabaseText::DatabaseText(const FontDatabase& database, std::string_view utf8, Font request,
                           canvas::ColorRole role) noexcept
    : fonts_{database}, font_{std::move(request)}, role_{role} {
    set_text(utf8);
}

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
    if (valid()) {
        relayout();
        owner_->resize_to_text(size());
    }
}

std::string_view DatabaseText::text() const noexcept {
    return text_;
}

base::SizeI DatabaseText::size() const noexcept {
    return layout_ ? layout_->bounds().size : base::SizeI{};
}

void DatabaseText::draw(const Painter& painter, base::PointI origin) const noexcept {
    if (layout_) {
        const auto offset = layout_->bounds().pos;
        layout_->draw(painter, {origin.x - offset.x, origin.y - offset.y}, role_);
    }
}

bool DatabaseText::set_text(std::string_view text) noexcept {
    // A view of the old text can be the input. Move overlapping ranges and
    // never release the old storage before a replacement has succeeded.
    if (text.size() <= inline_.size()) {
        if (!text.empty()) {
            std::char_traits<char>::move(inline_.data(), text.data(), text.size());
        }
        text_ = {inline_.data(), text.size()};
        extra_.reset();
    } else {
        if (!extra_ || text.size() > extra_.get_deleter().bytes) {
            auto next = base::try_host_buffer<char>(text.size());
            if (!next) {
                return false;
            }
            std::char_traits<char>::copy(next.get(), text.data(), text.size());
            extra_ = std::move(next);
        } else {
            std::char_traits<char>::move(extra_.get(), text.data(), text.size());
        }
        text_ = {extra_.get(), text.size()};
    }
    relayout();
    return true;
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
    layout_.emplace(fonts_, font_, text_, device_scale_);
}

} // namespace visor::ui::detail
