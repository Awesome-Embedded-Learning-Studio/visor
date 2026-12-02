/**
 * @file coverage_bitmap.hpp
 * @brief A borrowed bitmap of 8-bit pixel coverage values.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "visor/base/geometry/size.hpp"

namespace visor::draw {

/** @brief Raster rows whose bytes run from transparent (0) to opaque (255). */
struct CoverageBitmap {
    base::SizeI size;
    const std::uint8_t* pixels = nullptr; ///< First pixel of the top row.
    std::ptrdiff_t stride = 0;            ///< Byte offset to the next row.

    /** @return The coverage bytes in the given in-bounds row. */
    [[nodiscard]] std::span<const std::uint8_t> row(int y) const noexcept {
        return {pixels + (y * stride), static_cast<std::size_t>(size.w)};
    }
};

} // namespace visor::draw
