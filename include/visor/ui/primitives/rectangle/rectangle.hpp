/**
 * @file rectangle.hpp
 * @brief A filled panel with an optional inset border and per-corner rounding.
 */

#pragma once

#include "visor/canvas/color.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/**
 * @brief A filled panel. The border, if present, lies entirely inside its bounds.
 *
 * Direct assignment to fill is retained for initial setup. After attaching a
 * dirty sink, use set_fill() so a color change also requests a repaint.
 */
class Rectangle : public Widget {
  public:
    using Widget::Widget;

    canvas::ColorRole fill = canvas::ColorRole::Foreground;

    /** @brief Changes the fill role and requests a repaint on change. */
    void set_fill(canvas::ColorRole role) noexcept;

    /** @brief Sets the border role and width in pixels. A nonpositive width removes it. */
    void set_border(canvas::ColorRole role, int width = 1) noexcept;

    /** @brief Sets the four outer radii. Zero radii restore square corners. */
    void set_corner_radius(CornerRadius corners) noexcept;

  protected:
    /** @brief Paints the face before its border so their corner cuts coincide. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    canvas::ColorRole border_ = canvas::ColorRole::Border;
    CornerRadius corners_{};
    int border_width_ = 0;
};

} // namespace visor::ui
