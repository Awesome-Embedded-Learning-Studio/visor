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
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/desktop/font.hpp"
#include "visor/draw/coverage_bitmap.hpp"

namespace visor::desktop {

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
        std::vector<std::uint8_t> coverage;

        [[nodiscard]] std::size_t bytes() const noexcept {
            return sizeof(CachedGlyph) + coverage.size();
        }

        [[nodiscard]] RasterGlyph raster() const noexcept {
            const draw::CoverageBitmap mask{
                .size = size,
                .pixels = coverage.data(),
                .stride = size.w,
            };
            return {.offset = offset, .mask = mask};
        }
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
    std::vector<std::unique_ptr<Face>> faces;
    std::string default_family;
    std::vector<std::string> fallback_families;

    std::size_t cache_budget;
    std::size_t cache_bytes = 0;
    std::list<CachedGlyph> cache;
    std::map<GlyphKey, std::list<CachedGlyph>::iterator> cached_indices;
};

inline constexpr int kUnitsPerPixel = 64;

} // namespace visor::desktop
