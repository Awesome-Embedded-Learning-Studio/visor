/**
 * @file text_layout.hpp
 * @brief Glyph placement and measurement for plain UTF-8 text.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/font.hpp"

namespace visor::ui {

class Painter;

/** @brief A font-local glyph placed at a baseline point in the layout. */
struct PositionedGlyph {
    std::uint32_t id;
    base::PointI position;   ///< In device pixels, relative to the layout origin.
    std::size_t text_offset; ///< Byte offset in the original UTF-8 input.
};

/** @brief Consecutive glyphs from one face on one line. */
class GlyphRun {
  public:
    /** @return The registered family of the selected face. */
    [[nodiscard]] std::string_view family() const noexcept { return family_; }

    /** @return The positioned glyphs of this run. */
    [[nodiscard]] std::span<const PositionedGlyph> glyphs() const noexcept { return glyphs_; }

  private:
    friend class TextLayout;
    std::size_t face_ = 0;
    std::string family_;
    std::vector<PositionedGlyph> glyphs_;
};

/**
 * @brief Measures and draws bitmap or outline text.
 *
 * Supports left-to-right plain text with explicit line breaks. A missing code
 * point is tried against the configured fallback families. If none has it,
 * the layout tries U+FFFD and then uses the primary face's missing glyph.
 */
class TextLayout {
  public:
    /**
     * @brief Lays out text without populating the raster cache.
     * @param[in] fonts Application font database.
     * @param[in] font Requested family, size and weight.
     * @param[in] text UTF-8 bytes. The text must outlive a bitmap fallback layout.
     * @param[in] device_scale Physical pixels per logical pixel. Invalid scales use one.
     */
    TextLayout(const FontDatabase& fonts, const Font& font, std::string_view text,
               double device_scale = 1.0) noexcept;

    /**
     * @brief Lays out a bitmap font without allocating or copying the text.
     * @param[in] font Borrowed font whose storage must outlive the layout.
     * @param[in] text Borrowed UTF-8 text that must outlive the layout.
     * @param[in] scale Integer scale. Values below one use one.
     */
    TextLayout(const draw::MonoFont& font, std::string_view text, int scale = 1) noexcept;

    /** @return Outline glyph runs in drawing order, or an empty span for a bitmap layout. */
    [[nodiscard]] std::span<const GlyphRun> glyph_runs() const noexcept { return runs_; }

    /** @return The widest line advance and full line grid in device pixels. */
    [[nodiscard]] base::SizeI advance_size() const noexcept { return advance_size_; }

    /** @return The bounds of the glyph boxes relative to the layout origin. */
    [[nodiscard]] base::RectI ink_bounds() const noexcept { return ink_bounds_; }

    /** @return The union of advance size and glyph ink, including overhangs. */
    [[nodiscard]] base::RectI bounds() const noexcept;

    /** @brief Paints the retained glyph placements from a layout origin in scene coordinates. */
    void draw(const ui::Painter& painter, base::PointI origin,
              canvas::ColorRole role) const noexcept;

  private:
    struct BitmapText {
        const draw::MonoFont* font;
        std::string_view text;
        int scale;
    };

    void layout_bitmap(const draw::MonoFont& font, std::string_view text, int scale) noexcept;
    void layout_outline(const FontDatabase& fonts, const Font& font, std::string_view text,
                        double device_scale) noexcept;
    void draw_outline(const Painter& painter, base::PointI origin,
                      canvas::ColorRole role) const noexcept;

    std::optional<BitmapText> bitmap_;
    std::shared_ptr<FontDatabase::Impl> fonts_;
    std::vector<GlyphRun> runs_;
    base::SizeI advance_size_{};
    base::RectI ink_bounds_{};
    unsigned pixel_size_ = 1;
};

} // namespace visor::ui
