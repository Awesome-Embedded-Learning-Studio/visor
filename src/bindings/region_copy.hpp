/**
 * @file region_copy.hpp
 * @brief The flush-region copy work the hosts share: the acceptance
 * predicate, the color row copy and the mono pixel copy. Private to
 * src/bindings: nothing here is part of the public API.
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "visor/base/bit_ops/bitmask.hpp"
#include "visor/bindings/display.hpp"
#include "visor/canvas/pixel_traits.hpp"

namespace visor::host::detail {

/**
 * @brief The receiving test every host applies before a flush lands: the
 * format must match, the pixel pointer must be live, and the rectangle must
 * be non-empty and inside the screen.
 * @return True when the region is one this host accepts.
 */
[[nodiscard]] inline bool flush_region_acceptable(const FlushRegion& region, PixelFormat format,
                                                  int width, int height) noexcept {
    return region.format == format && region.pixels != nullptr && !region.rect.is_empty() &&
           region.rect.pos.x >= 0 && region.rect.pos.y >= 0 &&
           region.rect.pos.x + region.rect.size.w <= width &&
           region.rect.pos.y + region.rect.size.h <= height;
}

/**
 * @brief Copies a color format region's rows into dst, one whole-byte row at
 * a time.
 *
 * A color region is whole bytes per pixel, so the copy is a row copy. The
 * source stride comes from the region (a strip may be narrower than the
 * screen); the destination stride is the receiving buffer's own row. dst must
 * be a whole-frame buffer whose row 0 starts at dst.
 */
inline void copy_color_rows(std::uint8_t* dst, std::size_t dst_stride,
                            const FlushRegion& region) noexcept {
    const std::size_t pixel_bytes = region.format == PixelFormat::RGB565 ? 2U : 4U;
    const std::size_t row_width = static_cast<std::size_t>(region.rect.size.w) * pixel_bytes;
    const std::size_t dst_column = static_cast<std::size_t>(region.rect.pos.x) * pixel_bytes;
    for (int row = 0; row < region.rect.size.h; ++row) {
        const std::uint8_t* src_row =
            region.pixels + (static_cast<std::size_t>(row) * region.stride_bytes);
        std::uint8_t* dst_row =
            dst +
            ((static_cast<std::size_t>(region.rect.pos.y) + static_cast<std::size_t>(row)) *
             dst_stride) +
            dst_column;
        std::copy(src_row, src_row + row_width, dst_row);
    }
}

/**
 * @brief Copies a Mono1 region pixel by pixel, MSB first, the canvas's own
 * packing.
 *
 * pixels already points at the region's leading byte (the FlushRegion
 * contract), so the row walk starts there; the column index subtracts the
 * region's own leading byte to name the source byte for a global x. The walk
 * used to hop past the leading byte a second time, which every judgment
 * survived only because their regions began inside byte zero.
 */
inline void copy_mono_pixels(std::uint8_t* dst, std::size_t dst_stride,
                             const FlushRegion& region) noexcept {
    const std::size_t first_src_byte = static_cast<std::size_t>(region.rect.pos.x) / 8;
    for (int row = 0; row < region.rect.size.h; ++row) {
        const std::uint8_t* src =
            region.pixels + (static_cast<std::size_t>(row) * region.stride_bytes);
        std::uint8_t* dst_row =
            dst + (static_cast<std::size_t>(region.rect.pos.y + row) * dst_stride);
        for (int col = 0; col < region.rect.size.w; ++col) {
            const std::size_t x =
                static_cast<std::size_t>(region.rect.pos.x) + static_cast<std::size_t>(col);
            const std::size_t src_index = (x / 8) - first_src_byte;
            const base::bit::BitMask<std::uint8_t> src_word{src[src_index]};
            const bool on =
                src_word.has(base::bit::mask_bit<std::uint8_t>(canvas::pixel_bit_position(x)));
            const std::size_t dst_index = x / 8;
            base::bit::BitMask<std::uint8_t> dst_word{dst_row[dst_index]};
            dst_word.deposit(base::bit::bit_at(canvas::pixel_bit_position(x)), on ? 1 : 0);
            dst_row[dst_index] = dst_word.raw;
        }
    }
}

} // namespace visor::host::detail
