/**
 * @file label.hpp
 * @brief The stating control: text on screen, sized by its own measurement,
 * taking no input.
 */

#pragma once

#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/widgets/widget.hpp"

#ifdef VISOR_HAS_DESKTOP_FONTS
#    include <string>
#    include <variant>

#    include "visor/desktop/font.hpp"
#    include "visor/desktop/text_layout.hpp"
#endif

namespace visor::ui {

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
 * storage must outlive its use by the label. Desktop labels own their text
 * and keep a reference to the application's font database.
 */
class Label : public Widget {
  public:
    /** @brief Measures the text and bounds the label to exactly what it says. */
    Label(base::PointI origin, std::string_view text, const draw::MonoFont& font,
          canvas::ColorRole role = canvas::ColorRole::Foreground, int scale = 1) noexcept;

#ifdef VISOR_HAS_DESKTOP_FONTS
    /** @brief Lays out owned text using the application font database, which outlives the label. */
    Label(const desktop::FontDatabase& fonts, base::PointI origin, std::string_view text,
          desktop::Font font = desktop::Font(),
          canvas::ColorRole role = canvas::ColorRole::Foreground) noexcept;

    /** @brief Applies a font request to a desktop label using the current font selection rules. */
    void set_font(desktop::Font font) noexcept;

    /** @brief Updates a desktop label's physical pixels per logical pixel. */
    void set_device_scale(double scale) noexcept;
#endif

    /**
     * @brief Re-measures and resizes at the same origin. An unchanged text
     * reports nothing, matching set_visible's stance on no-op calls.
     */
    void set_text(std::string_view text) noexcept;

    /**
     * @brief The text the label shows.
     * @return A view of the current text, valid until the text changes.
     */
    [[nodiscard]] std::string_view text() const noexcept;

  protected:
    /** @brief Paints the text in the member role over the measured bounds. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    /** @brief Resizes at the same origin and marks the text area for repaint. */
    void resize_to_text(base::SizeI size) noexcept;

    /** @brief Borrowed text, glyph data and integer scale for a bitmap label. */
    struct BitmapText {
        std::string_view text;
        draw::MonoFont font;
        canvas::ColorRole role;
        int scale;
    };

#ifdef VISOR_HAS_DESKTOP_FONTS
    /** @brief A desktop font request, owned text and the layout reused on redraw. */
    struct DesktopText {
        /** @brief Copies the text and lays it out at the default device scale. */
        DesktopText(const desktop::FontDatabase& database, std::string_view utf8,
                    desktop::Font request, canvas::ColorRole color) noexcept;

        const desktop::FontDatabase& fonts;
        std::string text;
        desktop::Font font;
        canvas::ColorRole role;
        double device_scale = 1.0;
        desktop::TextLayout layout;
    };

    /** @brief Rebuilds the desktop layout and updates the label's bounds. */
    void relayout(DesktopText& content) noexcept;

    std::variant<BitmapText, DesktopText> content_;
#else
    BitmapText content_;
#endif
};

} // namespace visor::ui
