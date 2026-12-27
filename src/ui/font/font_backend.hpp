/**
 * @file font_backend.hpp
 * @brief FreeType face selection and the shared desktop glyph cache.
 */

#pragma once

#include <freetype/freetype.h>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/ui/font/font.hpp"

namespace visor::ui {

/** @brief Owns the registered faces and provides metrics and coverage to text layouts. */
struct FontDatabase::Impl {
    struct Face;

    /** @brief Distances above and below the baseline in device pixels. */
    struct LineMetrics {
        int ascent = 0;
        int below_baseline = 0;
    };

    /** @brief Advance in 26.6 pixels and ink bounds relative to the pen. */
    struct GlyphMetrics {
        std::int64_t advance_26_6;
        base::RectI ink;
    };

    /** @brief Borrowed coverage and its top-left offset from the pen. */
    struct RasterGlyph {
        base::PointI offset;
        draw::CoverageBitmap mask;
    };

    /** @brief Identifies a cached glyph by face, pixel size, and glyph index. */
    struct GlyphKey {
        std::size_t face;
        unsigned pixels;
        std::uint32_t glyph;

        auto operator<=>(const GlyphKey&) const = default;
    };

    /** @brief Owns one glyph's coverage and its position relative to the pen. */
    struct CachedGlyph {
        GlyphKey key;
        base::PointI offset;
        base::SizeI size;
        base::HostBuffer<std::uint8_t> coverage;

        /** @return The glyph's own bytes plus its coverage storage. */
        [[nodiscard]] std::size_t bytes() const noexcept;

        /** @return The cached coverage reborrowed as a raster glyph. */
        [[nodiscard]] RasterGlyph raster() const noexcept;
    };

    /** @brief Initializes FreeType and sets the raster cache budget in bytes. */
    explicit Impl(std::size_t budget) noexcept;
    ~Impl();

    [[nodiscard]] std::vector<std::size_t> resolve(const Font& font) const noexcept;
    [[nodiscard]] std::string_view family(std::size_t face) const noexcept;
    [[nodiscard]] LineMetrics line_metrics(std::size_t face, unsigned pixels) const noexcept;
    [[nodiscard]] std::uint32_t glyph_index(std::size_t face,
                                            std::uint32_t codepoint) const noexcept;
    [[nodiscard]] std::optional<GlyphMetrics> metrics(GlyphKey key) const noexcept;
    [[nodiscard]] std::optional<RasterGlyph> raster(GlyphKey key) noexcept;

    [[nodiscard]] std::optional<std::size_t> match(std::string_view family,
                                                   int weight) const noexcept;
    [[nodiscard]] RasterGlyph remember(GlyphKey key, RasterGlyph glyph) noexcept;

    FT_Library library = nullptr;
    std::vector<base::HostPtr<Face>> faces;
    std::string default_family;
    std::vector<std::string> fallback_families;

    std::size_t cache_budget;
    std::size_t cache_bytes = 0;
    std::list<CachedGlyph> cache;
    std::map<GlyphKey, std::list<CachedGlyph>::iterator> cached_indices;
};

inline constexpr int kUnitsPerPixel = 64;

/**
 * @brief Converts a 26.6 fixed-point unit count to whole pixels.
 * @param[in] units The value in 64ths of a pixel.
 * @return The value rounded to the nearest pixel, halves away from zero.
 */
[[nodiscard]] inline int round_pixels(std::int64_t units) noexcept {
    const auto half = units < 0 ? -(kUnitsPerPixel / 2) : kUnitsPerPixel / 2;
    return static_cast<int>((units + half) / kUnitsPerPixel);
}

/**
 * @brief Converts a 26.6 fixed-point unit count to whole pixels.
 * @param[in] units The value in 64ths of a pixel.
 * @return The value floored to the whole pixel below.
 */
[[nodiscard]] inline int floor_pixels(std::int64_t units) noexcept {
    return static_cast<int>(units / kUnitsPerPixel) - (units % kUnitsPerPixel < 0 ? 1 : 0);
}

/**
 * @brief Converts a 26.6 fixed-point unit count to whole pixels.
 * @param[in] units The value in 64ths of a pixel.
 * @return The value ceiled to the whole pixel above.
 */
[[nodiscard]] inline int ceil_pixels(std::int64_t units) noexcept {
    return static_cast<int>(units / kUnitsPerPixel) + (units % kUnitsPerPixel > 0 ? 1 : 0);
}

} // namespace visor::ui
