/**
 * @file text.hpp
 * @brief Text painting as bitmap blits over the Painter seam, plain and
 * clipped, in theme roles and raw inks.
 */

#pragma once

#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/painter.hpp"

namespace visor::ui {

/**
 * @brief   Paints one block of text as a run of bitmap blits.
 *
 * Not a Painter verb: text decomposes into draw_bitmap calls with no canvas
 * access of its own, so it stays a free function beside the seam instead of
 * growing the interface every raster profile must reimplement. Layout walks
 * draw::TextLayout -- the same cursor measure_text uses -- so what lands on
 * screen matches what was measured. Parts outside the frame clip silently,
 * scale below one clamps to one (both inherited from the bitmap verb), and
 * characters with no glyph paint nothing, exactly as they measured nothing.
 *
 * @param[in] at    Top-left corner of the text's line grid.
 * @param[in] scale Integer block scale, explicit for the same reason
 * draw_bitmap's is: the seam keeps no defaults.
 */
void draw_text(const Painter& painter, base::PointI at, const draw::MonoFont& font,
               std::string_view utf8, canvas::ColorRole role, int scale) noexcept;

/**
 * @brief The raw-ink twin: same walk, same layout, the glyphs paint in a color
 * straight from data instead of a theme slot. A terminal's SGR palette is
 * the caller this lane exists for.
 */
void draw_text(const Painter& painter, base::PointI at, const draw::MonoFont& font,
               std::string_view utf8, canvas::Ink ink, int scale) noexcept;

/** @brief Clips glyph ink to a control's content rectangle, including overhangs. */
void draw_text_clipped(const Painter& painter, base::RectI clip, base::PointI at,
                       const draw::MonoFont& font, std::string_view utf8, canvas::ColorRole role,
                       int scale) noexcept;

/** @brief The clipped walk's raw-ink twin. */
void draw_text_clipped(const Painter& painter, base::RectI clip, base::PointI at,
                       const draw::MonoFont& font, std::string_view utf8, canvas::Ink ink,
                       int scale) noexcept;

} // namespace visor::ui
