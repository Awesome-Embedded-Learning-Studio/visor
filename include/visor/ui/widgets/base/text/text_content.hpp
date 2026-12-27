/**
 * @file text_content.hpp
 * @brief Internal widget text interface and its borrowed bitmap implementation.
 */

#pragma once

#include <cstdint>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/font.hpp"

namespace visor::ui {
class Painter;
}

namespace visor::ui::detail {

/** @brief Whether a text setting is supported and requires a repaint. */
enum class TextUpdate : std::uint8_t { Unsupported, Unchanged, Changed };

/** @brief Measures and paints text independently of the widget's geometry. */
class TextContent {
  public:
    /** @brief Releases the selected content. */
    virtual ~TextContent() = default;
    /** @return The current UTF-8 text. */
    [[nodiscard]] virtual std::string_view text() const noexcept = 0;
    /** @return The measured size of the current text. */
    [[nodiscard]] virtual base::SizeI size() const noexcept = 0;
    /** @brief Paints the text at the widget's origin. */
    virtual void draw(const Painter& painter, base::PointI origin) const noexcept = 0;
    /** @return Whether the label acquired the initial text. */
    [[nodiscard]] virtual bool valid() const noexcept { return true; }
    /**
     * @brief Updates the text and its measurement.
     * @return False if the previous text had to be retained.
     */
    virtual bool set_text(std::string_view text) noexcept = 0;
    /** @brief Applies a font request.
     * @return Whether the font request was supported and changed the layout. */
    virtual TextUpdate set_font(Font font) noexcept = 0;
    /** @brief Applies a device scale.
     * @return Whether the device scale was supported and changed the layout.
     */
    virtual TextUpdate set_device_scale(double scale) noexcept = 0;
};

/** @brief Borrows text and glyph data without allocating. */
class BitmapText final : public TextContent {
  public:
    /** @brief Borrows text and copies the bitmap font view. */
    BitmapText(std::string_view text, const draw::MonoFont& font, canvas::ColorRole role,
               int scale) noexcept;
    /** @return The borrowed UTF-8 text. */
    [[nodiscard]] std::string_view text() const noexcept override;
    /** @return The measured size at the integer bitmap scale. */
    [[nodiscard]] base::SizeI size() const noexcept override;
    /** @brief Paints the bitmap text at the widget's origin. */
    void draw(const Painter& painter, base::PointI origin) const noexcept override;
    /**
     * @brief Borrows the new text without copying.
     * @return Always true.
     */
    bool set_text(std::string_view text) noexcept override;
    /** @brief Leaves the fixed bitmap font unchanged.
     * @return Unsupported for a bitmap font.
     */
    TextUpdate set_font(Font font) noexcept override;
    /** @brief Leaves the fixed bitmap scale unchanged.
     * @return Unsupported for a fixed bitmap scale.
     */
    TextUpdate set_device_scale(double scale) noexcept override;

  private:
    std::string_view text_;
    draw::MonoFont font_;
    canvas::ColorRole role_;
    int scale_;
};

} // namespace visor::ui::detail
