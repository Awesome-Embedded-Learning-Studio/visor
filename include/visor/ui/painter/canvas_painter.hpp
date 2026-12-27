/**
 * @file canvas_painter.hpp
 * @brief The Painter-to-canvas adapter: resolves theme roles into a target's
 * pixels once and clips every stroke to the scene window it stores.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_convert.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/draw/pen.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/shapes/rounded.hpp"
#include "visor/ui/style/theme.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace visor::ui {

/**
 * @brief Binds the runtime Painter interface to one concrete canvas type.
 *
 * The template half of the seam: a CanvasPainter borrows a canvas and a theme,
 * resolves every role to the target's pixel once in its constructor, and builds
 * a Pen per stroke. Widgets never see this type; only the code that owns a
 * canvas does -- a run loop builds one per frame and hands it to the tree as a
 * plain Painter reference.
 *
 * The window is the chapter-eleven addition: the core never assumes the buffer
 * equals the screen, so a painter carries the scene rectangle its buffer
 * stores. Widgets draw in scene coordinates; strokes outside the window are
 * clipped, strokes inside land shifted by the window origin. A full-frame
 * painter is the window case where the scene rectangle is the whole canvas.
 *
 * The role table is the C shape: seven roles resolved once into the target's
 * own pixels, so a fill or a plot pays one lookup, never a per-pixel switch.
 * The translation from Ink to pixel is the canvas's traits table, which is what
 * makes this painter work for every format: the verbs below hold a Pen over
 * CanvasT::Pixel and never name a format. A color canvas therefore keeps the
 * theme's grays, while a mono canvas folds every non-black RGB to lit.
 */
template <typename CanvasT>
class CanvasPainter final : public Painter {
  public:
    using Pixel = CanvasT::Pixel;

    /**
     * Whole-canvas window: the canvas is the entire scene, scene pixel (0, 0)
     * is the canvas corner.
     */
    explicit CanvasPainter(CanvasT& canvas, const Theme& theme = kLightTheme) noexcept
        : canvas_{canvas}, window_{
                               .pos = base::PointI{0, 0},
                               .size =
                                   base::SizeI{
                                       .w = static_cast<int>(CanvasT::kWidth),
                                       .h = static_cast<int>(CanvasT::kHeight),
                                   },
                           } {
        resolve(theme);
    }

    /**
     * Sub-window: the canvas stores exactly this scene rectangle, its pixel
     * (0, 0) holds the window's top-left corner. A window may be smaller than
     * the canvas (the tail strip of a rebuild); the surplus rows are left
     * untouched and never submitted.
     */
    CanvasPainter(CanvasT& canvas, base::RectI window, const Theme& theme = kLightTheme) noexcept
        : canvas_{canvas}, window_{window} {
        window_.size.w = std::min(window.size.w, static_cast<int>(CanvasT::kWidth));
        window_.size.h = std::min(window.size.h, static_cast<int>(CanvasT::kHeight));
        resolve(theme);
    }

    /** @return The scene window backed by this canvas. */
    [[nodiscard]] std::optional<base::RectI> visible_bounds() const noexcept override {
        return window_;
    }

    /** @brief Fills a half-open rectangle with the role's resolved pixel. */
    void fill(base::RectI area, canvas::ColorRole role) const noexcept override {
        fill_with(area, pixel(role));
    }

    /** @brief Fills a half-open rectangle with a raw ink folded through the canvas traits. */
    void fill(base::RectI area, canvas::Ink ink) const noexcept override {
        fill_with(area, CanvasT::Traits::from_ink(ink));
    }

    /** @brief Fills a rounded rectangle with the role's resolved pixel. */
    void fill_rounded(base::RectI area, canvas::ColorRole role,
                      const CornerRadius& radius) const noexcept override {
        rounded_with(area, radius, pixel(role));
    }

    /** @brief Fills a rounded rectangle with a raw ink folded through the traits. */
    void fill_rounded(base::RectI area, canvas::Ink ink,
                      const CornerRadius& radius) const noexcept override {
        rounded_with(area, radius, CanvasT::Traits::from_ink(ink));
    }

    /** @brief Folds each visible source ink through the destination's traits. */
    void draw_pixels(base::PointI at, const draw::PixelSource& source) const noexcept override {
        blit(at, source, [this](base::PointI point, canvas::Ink ink) {
            static_cast<void>(canvas_.set(point, CanvasT::Traits::from_ink(ink)));
        });
    }

    /** @brief Tints each set mask pixel with the resolved theme role. */
    void draw_pixels(base::PointI at, const draw::PixelSource& source, canvas::ColorRole role,
                     int scale) const noexcept override {
        mask_with(at, source, pixel(role), scale);
    }

    /** @brief Tints each set mask pixel with the supplied ink. */
    void draw_pixels(base::PointI at, const draw::PixelSource& source, canvas::Ink ink,
                     int scale) const noexcept override {
        mask_with(at, source, CanvasT::Traits::from_ink(ink), scale);
    }

    /** @brief Blends a coverage mask into the canvas in the resolved role's color. */
    void draw_coverage(base::PointI at, const draw::CoverageBitmap& source,
                       canvas::ColorRole role) const noexcept override {
        if constexpr (std::same_as<typename CanvasT::Traits, canvas::Rgb565Traits> ||
                      std::same_as<typename CanvasT::Traits, canvas::Xrgb8888Traits>) {
            coverage_with(at, source, pixel(role));
        } else {
            Painter::draw_coverage(at, source, role);
        }
    }

    /** @brief Paints one pixel in the role's resolved pixel. */
    void plot(base::PointI at, canvas::ColorRole role) const noexcept override {
        plot_with(at, pixel(role));
    }

    /** @brief Paints one pixel in a raw ink folded through the canvas traits. */
    void plot(base::PointI at, canvas::Ink ink) const noexcept override {
        plot_with(at, CanvasT::Traits::from_ink(ink));
    }

  private:
    [[nodiscard]] static std::uint32_t rgb_word(Pixel value) noexcept {
        if constexpr (std::same_as<typename CanvasT::Traits, canvas::Rgb565Traits>) {
            return canvas::rgb565_to_xrgb8888(value);
        } else {
            return value;
        }
    }

    [[nodiscard]] static canvas::Ink mix(std::uint32_t ink, std::uint32_t background,
                                         std::uint32_t coverage) noexcept {
        constexpr std::uint32_t opaque = 255;
        const auto channel = [=](unsigned shift) {
            const auto fg = (ink >> shift) & opaque;
            const auto bg = (background >> shift) & opaque;
            return ((fg * coverage) + (bg * (opaque - coverage)) + (opaque / 2)) / opaque;
        };
        return canvas::Ink::from_rgb((channel(16U) << 16U) | (channel(8U) << 8U) | channel(0U));
    }

    void coverage_with(base::PointI at, const draw::CoverageBitmap& source,
                       Pixel ink) const noexcept {
        const auto visible = draw::pixel_region(at, source.size, window_, 1);
        if (visible.is_empty() || source.pixels == nullptr) {
            return;
        }
        const auto buffer = at + visible.pos - window_.pos;
        const auto foreground = rgb_word(ink);
        for (int y = 0; y < visible.size.h; ++y) {
            const auto row =
                source.row(visible.pos.y + y).subspan(static_cast<std::size_t>(visible.pos.x));
            for (int x = 0; x < visible.size.w; ++x) {
                const auto coverage = row[static_cast<std::size_t>(x)];
                if (coverage != 0) {
                    const base::PointI point{buffer.x + x, buffer.y + y};
                    const auto blended = mix(foreground, rgb_word(canvas_.get(point)), coverage);
                    static_cast<void>(canvas_.set(point, CanvasT::Traits::from_ink(blended)));
                }
            }
        }
    }

    /**
     * The one stroke per verb, in the target's own pixel: both public
     * lanes -- the theme's precomputed table and the raw-ink traits fold --
     * converge here, so the clipping and Pen work lives exactly once.
     * Same stance as Pen toward out-of-bounds: a stroke outside the
     * window vanishes silently, stroke algorithms never check bounds.
     */
    void fill_with(base::RectI area, Pixel px) const noexcept {
        const auto visible = draw::pixel_region(area.pos, area.size, window_, 1);
        if (visible.is_empty()) {
            return;
        }
        const draw::Pen<CanvasT, Pixel> pen{canvas_, px};
        pen.fill({.pos = area.pos + visible.pos - window_.pos, .size = visible.size});
    }

    void plot_with(base::PointI at, Pixel px) const noexcept {
        const auto local = base::Point<std::int64_t>{at} - base::Point<std::int64_t>{window_.pos};
        if (local.x < 0 || local.y < 0 || local.x >= window_.size.w || local.y >= window_.size.h) {
            return;
        }
        const draw::Pen<CanvasT, Pixel> pen{canvas_, px};
        pen.plot(base::PointI{local});
    }

    void rounded_with(base::RectI area, const CornerRadius& radius, Pixel px) const noexcept {
        const auto visible = draw::pixel_region(area.pos, area.size, window_, 1);
        const draw::Pen<CanvasT, Pixel> pen{canvas_, px};
        for (int y = visible.pos.y; y < visible.pos.y + visible.size.h; ++y) {
            const auto span =
                base::intersect(visible, rounded_row({.pos = {}, .size = area.size}, radius, y));
            if (!span.is_empty()) {
                pen.fill({.pos = area.pos + span.pos - window_.pos, .size = span.size});
            }
        }
    }

    template <typename Store>
    void blit(base::PointI at, const draw::PixelSource& source, Store store) const noexcept {
        const auto visible = draw::pixel_region(at, source.size(), window_, 1);
        if (visible.is_empty()) {
            return;
        }
        const auto buffer = at + visible.pos - window_.pos;
        const auto part = visible.size == source.size() ? source : source.subregion(visible);
        part.for_each_pixel(
            [&](base::PointI local, canvas::Ink ink) { store(buffer + local, ink); });
    }

    void mask_with(base::PointI at, const draw::PixelSource& source, Pixel px,
                   int scale) const noexcept {
        const draw::Pen<CanvasT, Pixel> pen{canvas_, px};
        if (scale <= 1) {
            blit(at, source, [&pen](base::PointI point, canvas::Ink ink) {
                if (canvas::Mono1Traits::from_ink(ink)) {
                    pen.plot(point);
                }
            });
            return;
        }
        draw::for_each_mask_block(at, source, window_, scale,
                                  [&](base::RectI block) { pen.fill(shift_to_buffer(block)); });
    }

    /**
     * Resolves the seven roles into the target's pixels once per painter.
     * The Ink-to-pixel step is the canvas's traits table, so the rule that
     * used to live here as mono_ink now belongs to whatever format the canvas
     * was instantiated with. A new role without a theme entry falls back to
     * Foreground through Theme::ink, which keeps the table total while the
     * switch warns.
     */
    void resolve(const Theme& theme) noexcept {
        for (std::size_t i = 0; i < canvas::kColorRoleCount; ++i) {
            const auto role = static_cast<canvas::ColorRole>(i);
            const canvas::Ink ink = theme.ink(role);
            pixels_[i] = CanvasT::Traits::from_ink(ink);
        }
    }

    [[nodiscard]] Pixel pixel(canvas::ColorRole role) const noexcept {
        return pixels_[static_cast<std::size_t>(role)];
    }

    [[nodiscard]] base::RectI shift_to_buffer(base::RectI area) const noexcept {
        return base::RectI{
            .pos = base::PointI{area.pos.x - window_.pos.x, area.pos.y - window_.pos.y},
            .size = area.size,
        };
    }

    CanvasT& canvas_;
    base::RectI window_;
    std::array<Pixel, canvas::kColorRoleCount> pixels_{};
};

} // namespace visor::ui
