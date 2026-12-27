/**
 * @file scroll_view.hpp
 * @brief A vertical window onto content painted in document coordinates.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <optional>

namespace visor::ui {

/**
 * @brief Scrolls one paintable document, without a backing store or per-item widgets.
 *
 * Override draw_content() and on_content_down() in the same local space. The
 * painter's visible bounds already include the current strip. Ordinary widget
 * children remain in canvas coordinates and are not part of the document.
 */
class ScrollView : public Widget {
  public:
    /** @brief Sets the outer window, document height in pixels and integer UI scale. */
    explicit ScrollView(base::RectI bounds, int content_height = 0, int scale = 1) noexcept;

    /** @brief Resizes the document, clamping the old offset to the new range. */
    void set_content_height(int height) noexcept;
    /** @return The nonnegative document height. */
    [[nodiscard]] int content_height() const noexcept { return height_; }
    /** @brief Scales the scrollbar and default wheel step, not document coordinates. */
    void set_scale(int scale) noexcept;
    /** @return The integer scale, limited to 1 through 255. */
    [[nodiscard]] int scale() const noexcept { return scale_; }

    /** @return The window in canvas coordinates, excluding any scrollbar. */
    [[nodiscard]] base::RectI viewport() const noexcept;
    /** @return The thumb in canvas coordinates, empty without a scrollbar. */
    [[nodiscard]] base::RectI thumb_bounds() const noexcept;
    /** @return A document point, or no value on the scrollbar, outside or below content. */
    [[nodiscard]] std::optional<base::PointI> content_at(base::PointI at) const noexcept;
    /** @return The first document pixel row in the viewport. */
    [[nodiscard]] int scroll_offset() const noexcept { return offset_; }
    /** @return The last legal offset, zero when the document fits. */
    [[nodiscard]] int max_scroll_offset() const noexcept;
    /** @brief Scrolls in pixels, stopping at either end. */
    void set_scroll_offset(int offset) noexcept;

    /** @brief Starts a thumb drag, pages on the track or dispatches a content press. */
    void on_pointer_down(base::PointI at, host::Modifiers modifiers) noexcept override;
    /** @brief Continues a captured drag even beyond the window. */
    void on_pointer_move(base::PointI at) noexcept override;
    /** @brief Ends the drag at the release point. */
    void on_pointer_up(base::PointI at) noexcept override;
    /** @brief Drops a captured drag without synthesizing a release. */
    void on_pointer_cancel() noexcept override { grab_ = -1; }
    /** @brief Positive vertical detents move towards the end of the document. */
    void on_pointer_wheel(const host::PointerWheel& wheel) noexcept override;

  protected:
    /** @brief Clips and translates the document before drawing the scrollbar. */
    void on_draw(const Painter& painter) const noexcept override;
    /** @brief Ends drags and clamps the offset on a resize or move. */
    void on_bounds_changed() noexcept override;
    /** @brief Paints in document coordinates, with the first row at y = 0. */
    virtual void draw_content(const Painter& /*painter*/) const noexcept {}
    /** @brief Receives only presses within the document, in document coordinates. */
    virtual void on_content_down(base::PointI /*point*/, host::Modifiers /*modifiers*/) noexcept {}
    /** @return The vertical wheel step in document pixels. */
    [[nodiscard]] virtual int wheel_step() const noexcept { return 12 * scale_; }

  private:
    /** @return The track in canvas coordinates. */
    [[nodiscard]] base::RectI track() const noexcept;
    int height_;
    int scale_;
    int offset_ = 0;
    int grab_ = -1;
};

} // namespace visor::ui
