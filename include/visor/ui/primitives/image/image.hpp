/**
 * @file image.hpp
 * @brief Displays a borrowed pixel source inside a widget without a resize buffer.
 */

#pragma once

#include <cstdint>

#include "visor/base/geometry/rect.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/** @brief How a source is placed inside the image bounds. */
enum class ImageFit : std::uint8_t {
    Original, ///< Native resolution, aligned to the top left.
    Center,   ///< Native resolution, centered and cropped if necessary.
    Contain,  ///< Scale to show the whole image, leaving any margins untouched.
    Cover,    ///< Scale to fill the box and crop the excess equally on both sides.
};

/**
 * @brief Displays already decoded pixels, retaining their own colors.
 *
 * The widget copies the view, not the bytes. Keep the storage alive while the
 * view is installed and stable throughout a render pass, including every strip.
 * Both scaling modes preserve aspect ratio and use integer nearest-neighbor
 * sampling. Only the part inside the widget and the current strip is painted.
 */
class Image : public Widget {
  public:
    /** @brief An empty or invalid view paints nothing. */
    explicit Image(base::RectI bounds, const draw::PixelSource& source = {},
                   ImageFit fit = ImageFit::Original) noexcept;

    /** @brief Repaints even when the same view is passed after editing its bytes. */
    void set_source(const draw::PixelSource& source) noexcept;

    /** @brief Changes placement without changing the widget's layout. */
    void set_fit(ImageFit fit) noexcept;

    /** @return The current placement and scaling policy. */
    [[nodiscard]] ImageFit fit() const noexcept { return fit_; }

    /** @return The current non-owning view of the image. */
    [[nodiscard]] const draw::PixelSource& source() const noexcept { return source_; }

  protected:
    /** @brief Copies native pixels or samples the visible part of the scaled image. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    draw::PixelSource source_;
    ImageFit fit_;
};

} // namespace visor::ui
