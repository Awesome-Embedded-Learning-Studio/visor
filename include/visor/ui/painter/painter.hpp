/**
 * @file painter.hpp
 * @brief The drawing seam: the runtime verb interface widgets paint through,
 * bound to a concrete canvas by an adapter elsewhere.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/style/theme.hpp"

#include <optional>

namespace visor::ui {

/**
 * @brief Runtime drawing surface that widgets paint through.
 *
 * Widgets are runtime objects, while canvas types are sized at compile time, so
 * a widget cannot name the canvas it eventually paints on: a template
 * parameter here would lock the whole UI layer to one screen size. Painter is
 * the seam between those two worlds: widgets see only this interface, and a
 * small adapter (one per raster profile) binds it to a concrete canvas. The
 * verbs mirror the Pen vocabulary on purpose, so chapter five's clipping and
 * half-open rectangle semantics keep applying unchanged underneath.
 */
class Painter {
  public:
    /** @return A conservative visible rectangle in drawing coordinates, or no known bound. */
    [[nodiscard]] virtual std::optional<base::RectI> visible_bounds() const noexcept {
        return std::nullopt;
    }

    /** @brief Fills a half-open rectangle with one color role; out-of-frame parts clip silently. */
    virtual void fill(base::RectI area, canvas::ColorRole role) const noexcept = 0;
    /**
     * @brief Paints a single pixel in one color role; a point outside the frame
     * is dropped silently.
     */
    virtual void plot(base::PointI at, canvas::ColorRole role) const noexcept = 0;
    /**
     * @brief Copies source colors, including black, through the target's pixel traits.
     * Mono bits become black and white. The source borrows its storage for the call.
     * Empty sources and pixels outside the visible bounds paint nothing.
     */
    virtual void draw_pixels(base::PointI at, const draw::PixelSource& source) const noexcept = 0;
    /**
     * @brief Uses the source as a mask: each non-black pixel paints a square of
     * the role's color, while black leaves the destination untouched. The explicit
     * integer scale sets the square's side and clamps to at least one.
     */
    virtual void draw_pixels(base::PointI at, const draw::PixelSource& source,
                             canvas::ColorRole role, int scale) const noexcept = 0;
    /**
     * @brief Fills a rectangle with its corners rounded per radius: every row
     * paints one span, the span's insets follow the corner discs (a pixel
     * in a corner's zone stays dark when its corner point lies outside the
     * quarter disc). Radius zero is the plain fill, an oversized radius
     * clamps into a capsule, parts outside the frame clip silently.
     */
    virtual void fill_rounded(base::RectI area, canvas::ColorRole role,
                              const CornerRadius& radius) const noexcept = 0;
    /**
     * @brief Fills a half-open rectangle with a raw ink, straight from data.
     * The raw-ink lane, one overload beside every role verb: a color value
     * straight from data -- a terminal's SGR palette, decoded imagery --
     * rides these without inventing a theme slot for it. Targets fold the
     * ink through their own traits: a mono canvas takes the polarity, a
     * 565 canvas quantizes.
     */
    virtual void fill(base::RectI area, canvas::Ink ink) const noexcept = 0;
    /** @brief Plots one pixel at a raw ink; same silent-drop stance as the role verb. */
    virtual void plot(base::PointI at, canvas::Ink ink) const noexcept = 0;
    /**
     * @brief Tints the source mask with raw ink, with the same scaling as the role overload.
     */
    virtual void draw_pixels(base::PointI at, const draw::PixelSource& source, canvas::Ink ink,
                             int scale) const noexcept = 0;
    /**
     * @brief The rounded fill in a raw ink; radius zero is the plain fill, same
     * clamps as the role verb.
     */
    virtual void fill_rounded(base::RectI area, canvas::Ink ink,
                              const CornerRadius& radius) const noexcept = 0;

    /**
     * @brief Paints a coverage mask. By default coverage of at least half is
     * opaque.
     */
    virtual void draw_coverage(base::PointI at, const draw::CoverageBitmap& source,
                               canvas::ColorRole role) const noexcept;

  protected:
    // Non-virtual and protected: implementations are owned by their creator, never
    // deleted through a Painter pointer, so the class carries no vtable dtor cost.
    ~Painter() = default;
};

} // namespace visor::ui
