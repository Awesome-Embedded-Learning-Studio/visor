#include "visor/ui/font/font.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace visor::ui {

FontDatabase::FontDatabase(std::size_t /*cache_bytes*/) noexcept {}

FontDatabase::~FontDatabase() = default;

bool FontDatabase::supports_file_loading() noexcept {
    return false;
}

// The backend that does file loading keeps these member functions, so this
// build mirrors the same interface instead of diverging the class layout.
// NOLINTBEGIN(readability-convert-member-functions-to-static)
std::expected<std::string, FontLoadError>
FontDatabase::add_file(std::string_view /*path*/, std::string_view /*family*/,
                       std::uint16_t /*face_index*/) noexcept {
    return std::unexpected(FontLoadError::Unsupported);
}

std::size_t FontDatabase::cached_glyph_bytes() const noexcept {
    return 0;
}
// NOLINTEND(readability-convert-member-functions-to-static)

void FontDatabase::set_default_family(std::string_view /*family*/) noexcept {}

void FontDatabase::set_fallback_families(std::span<const std::string_view> /*families*/) noexcept {}

} // namespace visor::ui
