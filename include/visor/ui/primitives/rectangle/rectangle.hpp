/**
 * @file rectangle.hpp
 * @brief The simplest decoration widget: one filled rectangle, no state, no
 * events.
 */

#pragma once

#include "visor/canvas/color.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/**
 * @brief The simplest decoration: a filled rectangle with no state and no events.
 *
 * Its public role member is deliberate -- a decoration has nothing to protect,
 * and tests set the role directly.
 */
class Rectangle : public Widget {
  public:
    using Widget::Widget;

    canvas::ColorRole fill = canvas::ColorRole::Foreground;

  protected:
    /** @brief Paints the rectangle: one fill in the member role. */
    void on_draw(const Painter& painter) const noexcept override;
};

} // namespace visor::ui
