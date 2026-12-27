/**
 * @file application.hpp
 * @brief Application-wide defaults for widgets.
 */

#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "visor/ui/font/font.hpp"
#include "visor/ui/style/theme.hpp"

namespace visor::ui {

namespace detail {
class DatabaseText;
}

/** @brief Provides application-wide settings without a startup step. Use on the UI thread. */
class Application {
  public:
    /** @return The current application theme. */
    [[nodiscard]] static const Theme& theme() noexcept;
    /** @brief Copies the theme. Inheriting trees repaint on their next dirty render. */
    static void set_theme(const Theme& theme) noexcept;
    /** @return The default font request applied to labels that inherit it. */
    [[nodiscard]] static const Font& default_font() noexcept;
    /** @brief Changes the default outline font request and remeasures inheriting labels. */
    static void set_default_font(Font font) noexcept;
    /**
     * @brief Changes the bitmap used when no outline face is registered.
     * @param[in] font Borrowed bitmap font. Its object and glyph data must outlive layouts using
     * it.
     */
    static void set_default_bitmap_font(const draw::MonoFont& font) noexcept;
    /**
     * @brief Registers a font file and refreshes inheriting labels on success.
     * @return The registered family name, or the reason loading failed.
     */
    [[nodiscard]] static std::expected<std::string, FontLoadError>
    add_font_file(std::string_view path, std::string_view family = {},
                  std::uint16_t face_index = 0) noexcept;
    /** @brief Copies the ordered fallback families and refreshes inheriting labels. */
    static void set_font_fallbacks(std::span<const std::string_view> families) noexcept;

  private:
    friend class DirtyRegions;
    friend class detail::DatabaseText;
    Application() = default;
    static Application& instance() noexcept;
    FontDatabase& font_database() noexcept;
    void refresh_labels() noexcept;

    Theme theme_{};
    std::uint32_t theme_revision_ = 0;
    Font font_{};
    const draw::MonoFont* bitmap_ = nullptr;
    std::optional<FontDatabase> fonts_;
    detail::DatabaseText* labels_ = nullptr;
};

} // namespace visor::ui
