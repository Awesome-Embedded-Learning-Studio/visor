#include "visor/ui/runtime/application.hpp"

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/base/text/database_text.hpp"

namespace visor::ui {

Application& Application::instance() noexcept {
    static Application app;
    return app;
}

const Theme& Application::theme() noexcept {
    return instance().theme_;
}

void Application::set_theme(const Theme& theme) noexcept {
    auto& app = instance();
    app.theme_ = theme;
    ++app.theme_revision_;
}

const Font& Application::default_font() noexcept {
    return instance().font_;
}

void Application::set_default_font(Font font) noexcept {
    auto& app = instance();
    app.font_ = std::move(font);
    app.refresh_labels();
}

void Application::set_default_bitmap_font(const draw::MonoFont& font) noexcept {
    auto& app = instance();
    app.bitmap_ = &font;
    if (app.fonts_) {
        app.fonts_->bitmap_fallback_ = &font;
    }
    app.refresh_labels();
}

std::expected<std::string, FontLoadError>
Application::add_font_file(std::string_view path, std::string_view family,
                           std::uint16_t face_index) noexcept {
    auto& app = instance();
    auto result = app.font_database().add_file(path, family, face_index);
    if (result) {
        app.refresh_labels();
    }
    return result;
}

void Application::set_font_fallbacks(std::span<const std::string_view> families) noexcept {
    auto& app = instance();
    app.font_database().set_fallback_families(families);
    app.refresh_labels();
}

FontDatabase& Application::font_database() noexcept {
    if (!fonts_) {
        fonts_.emplace(bitmap_ == nullptr ? kDefaultBitmapFont : *bitmap_);
    }
    return *fonts_;
}

void Application::refresh_labels() noexcept {
    for (auto* label = labels_; label != nullptr; label = label->next_) {
        label->apply_default_font(font_);
    }
}

} // namespace visor::ui
