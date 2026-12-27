/**
 * @file pixel_source.hpp
 * @brief Borrowed pixel rows, checked once before reading or clipping them.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/bindings/display.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_convert.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/draw/mono_bitmap.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace visor::draw {

namespace detail {

/** @return A wide clipping rectangle whose last pixel still fits in integer coordinates. */
[[nodiscard]] constexpr base::Rect<std::int64_t> pixel_window(base::RectI clip) noexcept {
    using Wide = std::int64_t;
    constexpr Wide limit = static_cast<Wide>(std::numeric_limits<int>::max()) + 1;
    return {
        .pos = base::Point<Wide>{clip.pos},
        .size =
            {
                .w = std::min<Wide>(clip.size.w, limit - clip.pos.x),
                .h = std::min<Wide>(clip.size.h, limit - clip.pos.y),
            },
    };
}

} // namespace detail

/**
 * @brief Returns the source pixels whose scaled blocks intersect the scene clip.
 *
 * The first and last visible samples may be partial blocks. Project in wide
 * coordinates before narrowing to the source grid; neither a far-off origin nor
 * a large scale should wrap a hidden image into the visible area.
 * @return A half-open, unscaled source rectangle, empty for no overlap.
 */
[[nodiscard]] constexpr base::RectI pixel_region(base::PointI at, base::SizeI size,
                                                 base::RectI clip, int scale) noexcept {
    using Wide = std::int64_t;
    const Wide factor = std::max(1, scale);
    const base::Rect<Wide> image{
        .pos = base::Point<Wide>{at},
        .size = {.w = size.w * factor, .h = size.h * factor},
    };
    const auto visible = base::intersect(image, detail::pixel_window(clip));
    if (visible.is_empty()) {
        return {};
    }
    const auto offset = visible.pos - image.pos;
    if (factor == 1) {
        return {
            .pos = base::PointI{offset},
            .size =
                {
                    .w = static_cast<int>(visible.size.w),
                    .h = static_cast<int>(visible.size.h),
                },
        };
    }
    // Both endpoints are representable scene coordinates. Their nonnegative
    // distance fits in unsigned, avoiding software 64-bit division on Cortex-M.
    const auto index = [step = static_cast<unsigned>(factor)](Wide distance) {
        return static_cast<int>(static_cast<unsigned>(distance) / step);
    };
    const base::PointI first{index(offset.x), index(offset.y)};
    return {
        .pos = first,
        .size =
            {
                .w = index(offset.x + visible.size.w - 1) - first.x + 1,
                .h = index(offset.y + visible.size.h - 1) - first.y + 1,
            },
    };
}

/**
 * @brief A non-owning, read-only view of packed Mono1, RGB565 or XRGB8888 pixels.
 *
 * The caller keeps the bytes alive and stable while painting. Packing matches
 * the canvas traits: MSB first for Mono1, low byte first for color, with no
 * alignment requirement. Invalid input creates an empty view, never a partial
 * image. A subregion borrows the same storage and can start in mid-byte.
 */
class PixelSource {
  private:
    // Select the byte-wise reader once for either a single sample or a complete blit.
    template <typename Visitor>
    constexpr void with_reader(Visitor visit) const noexcept {
        switch (format_) {
            case host::PixelFormat::RGB565:
                visit([](const std::uint8_t* row, std::size_t x) {
                    const auto value = canvas::Rgb565Traits::load(row, x);
                    return canvas::Ink{canvas::rgb565_to_xrgb8888(value)};
                });
                break;
            case host::PixelFormat::XRGB8888:
                visit([](const std::uint8_t* row, std::size_t x) {
                    return canvas::Ink::from_rgb(canvas::Xrgb8888Traits::load(row, x));
                });
                break;
            case host::PixelFormat::Mono1:
                visit([](const std::uint8_t* row, std::size_t x) {
                    return canvas::Mono1Traits::load(row, x) ? canvas::Ink::white()
                                                             : canvas::Ink::black();
                });
                break;
        }
    }

  public:
    /** @brief Creates an empty view. */
    constexpr PixelSource() noexcept = default;

    /**
     * @brief Validates the format, dimensions, row spacing and supplied byte extent.
     * Padding after the final row is optional. A stride shorter than a row is invalid.
     */
    constexpr PixelSource(host::PixelFormat format, base::SizeI size,
                          std::span<const std::uint8_t> bytes, std::size_t stride_bytes) noexcept {
        if (size.w <= 0 || size.h <= 0 || bytes.empty()) {
            return;
        }
        if !consteval {
            if (bytes.data() == nullptr) {
                return;
            }
        }
        const auto width = static_cast<std::size_t>(size.w);
        const auto row = checked_row_bytes(format, width);
        // Divide the remaining budget rather than multiplying a caller-controlled stride.
        if (row == 0 || stride_bytes < row || bytes.size() < row ||
            static_cast<std::size_t>(size.h - 1) > (bytes.size() - row) / stride_bytes) {
            return;
        }
        rows_ = bytes.data();
        size_ = size;
        stride_ = stride_bytes;
        format_ = format;
    }

    /** @brief Borrows a packed glyph or generated bitmap without expanding its bits. */
    constexpr explicit PixelSource(const MonoBitmap& bitmap) noexcept {
        constexpr auto largest = std::numeric_limits<int>::max();
        if (bitmap.width <= largest && bitmap.height <= largest) {
            *this = PixelSource{host::PixelFormat::Mono1,
                                {
                                    .w = static_cast<int>(bitmap.width),
                                    .h = static_cast<int>(bitmap.height),
                                },
                                bitmap.rows,
                                bitmap.stride()};
        }
    }

    /** @return True for a nonempty view with all addressed bytes present. */
    [[nodiscard]] constexpr bool valid() const noexcept { return size_.w > 0; }

    /** @return The extent in pixels, zero in both dimensions for an invalid source. */
    [[nodiscard]] constexpr base::SizeI size() const noexcept { return size_; }

    /** @return The byte layout of the source rows. */
    [[nodiscard]] constexpr host::PixelFormat format() const noexcept { return format_; }

    /** @return The byte offset between consecutive row starts, including padding. */
    [[nodiscard]] constexpr std::size_t stride_bytes() const noexcept { return stride_; }

    /** @return The overlap with a source-local rectangle, rebased to (0, 0). */
    [[nodiscard]] constexpr PixelSource subregion(base::RectI area) const noexcept {
        const auto part = pixel_region({}, size_, area, 1);
        if (part.is_empty()) {
            return {};
        }
        PixelSource view = *this;
        view.rows_ += static_cast<std::size_t>(part.pos.y) * stride_;
        // Keeping the original row start makes nested, non-byte-aligned crops exact.
        view.first_x_ += static_cast<std::size_t>(part.pos.x);
        view.size_ = part.size;
        return view;
    }

    /** @return Opaque source ink, with unset mono bits and out-of-range samples black. */
    [[nodiscard]] constexpr canvas::Ink pixel(base::PointI at) const noexcept {
        if (!base::RectI{.pos = {}, .size = size_}.contains(at)) {
            return canvas::Ink::black();
        }
        canvas::Ink value;
        with_reader([&](auto read) {
            value = read(rows_ + (static_cast<std::size_t>(at.y) * stride_),
                         first_x_ + static_cast<std::size_t>(at.x));
        });
        return value;
    }

    /** @return True for a set mono bit or a non-black color, ignoring the X byte. */
    [[nodiscard]] constexpr bool mask(base::PointI at) const noexcept {
        return canvas::Mono1Traits::from_ink(pixel(at));
    }

    /**
     * @brief Visits each local point and its opaque ink, in row order.
     * Choose the unpacker once per blit, outside the pixel loop. The visitor must not throw.
     */
    template <typename Visitor>
    constexpr void for_each_pixel(Visitor visit) const noexcept {
        with_reader([&](auto read) {
            for (int y = 0; y < size_.h; ++y) {
                const auto* row = rows_ + (static_cast<std::size_t>(y) * stride_);
                for (int x = 0; x < size_.w; ++x) {
                    visit(base::PointI{x, y}, read(row, first_x_ + static_cast<std::size_t>(x)));
                }
            }
        });
    }

  private:
    [[nodiscard]] static constexpr std::size_t checked_row_bytes(host::PixelFormat format,
                                                                 std::size_t width) noexcept {
        switch (format) {
            case host::PixelFormat::Mono1:
                return canvas::Mono1Traits::bytes_per_row(width);
            case host::PixelFormat::RGB565:
            case host::PixelFormat::XRGB8888:
                if (width <= std::numeric_limits<std::size_t>::max() / host::row_bytes(format, 1)) {
                    return host::row_bytes(format, width);
                }
                break;
        }
        return 0;
    }

    const std::uint8_t* rows_ = nullptr;
    std::size_t stride_ = 0;
    std::size_t first_x_ = 0;
    base::SizeI size_{};
    host::PixelFormat format_ = host::PixelFormat::Mono1;
};

/**
 * @brief Emits only the visible part of each lit block, in scene coordinates.
 *
 * Scale is anchored to the original image, not the first visible pixel. The
 * visitor must not throw. A strip only examines source pixels it can display.
 */
template <typename Visitor>
constexpr void for_each_mask_block(base::PointI at, const PixelSource& source, base::RectI clip,
                                   int scale, Visitor emit) noexcept {
    using Wide = std::int64_t;
    const Wide factor = std::max(1, scale);
    const auto part = pixel_region(at, source.size(), clip, scale);
    if (part.is_empty()) {
        return;
    }
    const auto window = detail::pixel_window(clip);
    const auto samples = part.size == source.size() ? source : source.subregion(part);
    samples.for_each_pixel([&](base::PointI local, canvas::Ink ink) {
        if (!canvas::Mono1Traits::from_ink(ink)) {
            return;
        }
        const auto sample = base::Point<Wide>{local + part.pos};
        const base::Rect<Wide> block{
            .pos = base::Point<Wide>{at} + (sample * factor),
            .size = {.w = factor, .h = factor},
        };
        const auto visible = base::intersect(block, window);
        emit(base::RectI{
            .pos = base::PointI{visible.pos},
            .size =
                {
                    .w = static_cast<int>(visible.size.w),
                    .h = static_cast<int>(visible.size.h),
                },
        });
    });
}

} // namespace visor::draw
