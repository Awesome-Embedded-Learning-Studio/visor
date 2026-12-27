/**
 * @file clipped_painter.hpp
 * @brief A translated, clipped view of another painter.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/style/theme.hpp"

#include <optional>

namespace visor::ui {

/**
 * @brief Restricts drawing to a half-open window without allocating a buffer.
 *
 * The parent painter must outlive the view. The clip is in parent coordinates,
 * while all drawing and visible_bounds() use local coordinates. The local point
 * (0, 0) maps to offset in the parent, independently of the clip's origin.
 * Views can be nested; each one also respects its parent's visible bounds.
 */
class ClippedPainter final : public Painter {
  public:
    /** @brief Borrows a painter and caches the effective window for this view. */
    ClippedPainter(const Painter& painter, base::RectI clip, base::PointI offset = {}) noexcept;

    /** @return The effective local window, including an empty window when fully hidden. */
    [[nodiscard]] std::optional<base::RectI> visible_bounds() const noexcept override;

    /** @brief Fills the visible part of a rectangle with a theme color. */
    void fill(base::RectI area, canvas::ColorRole role) const noexcept override;
    /** @brief Fills the visible part of a rectangle with raw ink. */
    void fill(base::RectI area, canvas::Ink ink) const noexcept override;
    /** @brief Plots a visible point with a theme color. */
    void plot(base::PointI at, canvas::ColorRole role) const noexcept override;
    /** @brief Plots a visible point with raw ink. */
    void plot(base::PointI at, canvas::Ink ink) const noexcept override;

    /** @brief Copies the visible source pixels, including black. */
    void draw_pixels(base::PointI at, const draw::PixelSource& source) const noexcept override;
    /** @brief Paints the mask in a theme color, scaling from the original origin. */
    void draw_pixels(base::PointI at, const draw::PixelSource& source, canvas::ColorRole role,
                     int scale) const noexcept override;
    /** @brief Paints the mask with raw ink, scaling from the original origin. */
    void draw_pixels(base::PointI at, const draw::PixelSource& source, canvas::Ink ink,
                     int scale) const noexcept override;
    /** @brief Keeps the parent's blending policy for the visible coverage samples. */
    void draw_coverage(base::PointI at, const draw::CoverageBitmap& source,
                       canvas::ColorRole role) const noexcept override;

    /** @brief Clips the spans of the original rounded rectangle in a theme color. */
    void fill_rounded(base::RectI area, canvas::ColorRole role,
                      const CornerRadius& radius) const noexcept override;
    /** @brief Clips the spans of the original rounded rectangle in raw ink. */
    void fill_rounded(base::RectI area, canvas::Ink ink,
                      const CornerRadius& radius) const noexcept override;

  private:
    template <typename Color>
    void mask_with(base::PointI at, const draw::PixelSource& source, Color color,
                   int scale) const noexcept;

    template <typename Color>
    void rounded_with(base::RectI area, Color color, const CornerRadius& radius) const noexcept;

    const Painter& parent_;
    base::RectI window_;
    base::PointI offset_;
};

} // namespace visor::ui
