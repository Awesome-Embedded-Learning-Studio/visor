/**
 * @file font.hpp
 * @brief Application font requests and registered desktop fonts.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace visor::desktop {

/** @brief A font request for desktop text, independent of its backing file. */
struct Font {
    // GCC warns about an omitted family in designated initializers without this default.
    // NOLINTNEXTLINE(readability-redundant-member-init)
    std::string family{}; ///< Empty selects the application's default family.
    int pixel_size = 16;  ///< Logical pixel size. Nonpositive sizes use one pixel.
    int weight = 400;     ///< OpenType weight, from 1 to 1000. Regular is 400 and bold is 700.
};

/** @brief Errors that can occur while registering a font file. */
enum class FontLoadError : std::uint8_t {
    FileUnreadable,
    LibraryUnavailable,
    FaceUnavailable,
    UnsupportedFace,
};

/**
 * @brief Registers application fonts, selects faces, and owns the shared raster cache.
 *
 * Link visor.desktop to use the database. Use the database and its layouts on
 * the UI thread. Changes to registration or fallback apply to new layouts.
 */
class FontDatabase {
  public:
    /**
     * @brief Creates an empty application font database.
     * @param[in] cache_bytes Budget for cached coverage and glyph records. Zero disables caching.
     */
    explicit FontDatabase(std::size_t cache_bytes = std::size_t{1024} * 1024U) noexcept;
    /** @brief Releases the application database. Layouts retain their selected fonts. */
    ~FontDatabase();

    FontDatabase(const FontDatabase&) = delete;
    FontDatabase& operator=(const FontDatabase&) = delete;

    /**
     * @brief Registers a scalable Unicode face from a local font file.
     * @param[in] path Font file path.
     * @param[in] family Application family name. An empty name uses the face's family name.
     * @param[in] face_index Index within a file that contains multiple faces.
     * @return The registered family name, or the reason registration failed.
     */
    [[nodiscard]] std::expected<std::string, FontLoadError>
    add_file(const std::filesystem::path& path, std::string_view family = {},
             std::uint16_t face_index = 0) noexcept;

    /** @brief Selects the default family for empty and unknown requests. */
    void set_default_family(std::string_view family) noexcept;

    /** @brief Copies the ordered list of families to try for missing glyphs. */
    void set_fallback_families(std::span<const std::string_view> families) noexcept;

    /** @return Bytes in use by cached coverage and glyph records. */
    [[nodiscard]] std::size_t cached_glyph_bytes() const noexcept;

  private:
    friend class TextLayout;
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

} // namespace visor::desktop
