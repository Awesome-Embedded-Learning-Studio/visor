/**
 * @file separator.hpp
 * @brief A horizontal or vertical dividing rule centered in its widget bounds.
 */

#pragma once

#include <cstdint>

#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/** @brief The axis along which a rule extends. */
enum class Orientation : std::uint8_t { Horizontal, Vertical };

/** @brief A centered rule that leaves the surrounding pixels untouched. */
class Separator : public Widget {
  public:
    /** @brief Starts with a one-pixel rule spanning the requested axis. */
    explicit Separator(base::RectI bounds, Orientation orientation = Orientation::Horizontal,
                       canvas::ColorRole role = canvas::ColorRole::Border) noexcept;

    /** @brief Chooses the axis without changing the surrounding layout. */
    void set_orientation(Orientation orientation) noexcept;

    /** @brief Changes the theme role used for the rule. */
    void set_color(canvas::ColorRole role) noexcept;

    /** @brief Sets thickness in pixels. A nonpositive thickness hides the rule. */
    void set_thickness(int thickness) noexcept;

  protected:
    /** @brief Centers the rule across the shorter stroke dimension, clipped to the box. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    Orientation orientation_;
    canvas::ColorRole role_;
    int thickness_ = 1;
};

} // namespace visor::ui
