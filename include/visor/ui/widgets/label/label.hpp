/**
 * @file label.hpp
 * @brief The stating control: text on screen, sized by its own measurement,
 * taking no input.
 */

#pragma once

#include <string_view>
#include <variant>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/widgets/base/text/text_content.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

namespace detail {
class DatabaseText;
}

/**
 * @brief Text on screen, sized by its own content.
 *
 * The first control that measures itself: the constructor takes an origin
 * (not a rectangle) and derives the bounds from the font's measurement of
 * the text, so a label always exactly wraps what it says. set_text
 * re-measures at the same origin and resizes the box, reporting both the
 * old and the new area as owed repaint.
 *
 * The bitmap constructor borrows text and the backing font data. Their
 * storage must outlive its use by the label. Database-backed labels own their
 * text and keep a reference to the application's font database.
 */
class Label : public Widget {
  public:
    /** @brief Owns the text and follows the application's default font. */
    Label(base::PointI origin, std::string_view text,
          canvas::ColorRole role = canvas::ColorRole::Foreground) noexcept;

    /** @brief Measures the text and bounds the label to exactly what it says. */
    Label(base::PointI origin, std::string_view text, const draw::MonoFont& font,
          canvas::ColorRole role = canvas::ColorRole::Foreground, int scale = 1) noexcept;

    /** @brief Lays out owned text using the application font database, which outlives the label. */
    Label(const FontDatabase& fonts, base::PointI origin, std::string_view text, Font font = Font(),
          canvas::ColorRole role = canvas::ColorRole::Foreground) noexcept;

    /** @brief Releases any owned text and layout. */
    ~Label() override;

    /**
     * @brief Updates the database-backed label's outline font request and remeasures the text.
     * @return False for labels constructed directly with a fixed bitmap font.
     */
    bool set_font(Font font) noexcept;

    /**
     * @brief Updates the database-backed label's outline scale in device pixels per logical pixel.
     * @return False for labels constructed directly with a fixed bitmap font.
     */
    bool set_device_scale(double scale) noexcept;

    /** @return False if the initial text or its storage could not be acquired. */
    [[nodiscard]] bool valid() const noexcept;

    /**
     * @brief Re-measures and resizes at the same origin. An unchanged text
     * reports nothing, matching set_visible's stance on no-op calls.
     * @return False on storage failure. The old text and bounds are unchanged.
     */
    bool set_text(std::string_view text) noexcept;

    /**
     * @brief The text the label shows.
     * @return A view of the current text, valid until the text changes.
     */
    [[nodiscard]] std::string_view text() const noexcept;

  protected:
    /** @brief Paints the text in the member role over the measured bounds. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    friend class detail::DatabaseText;
    /** @brief Resizes at the same origin and marks the text area for repaint. */
    void resize_to_text(base::SizeI size) noexcept;

    bool apply_text_update(detail::TextUpdate update) noexcept;

    // The selected implementation stays in place for the widget's lifetime.
    std::variant<detail::BitmapText, base::HostPtr<detail::DatabaseText>> storage_;
    detail::TextContent* content_;
};

} // namespace visor::ui
