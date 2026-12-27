#include "visor/ui/font/font.hpp"

#include <freetype/freetype.h>
#include <freetype/ftimage.h>
#include <freetype/ftoutln.h>
#include <freetype/ftsystem.h>
#include <freetype/tttables.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "font_backend.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/draw/coverage_bitmap.hpp"
#include "visor/ui/widgets/base/text/utf8.hpp"

namespace visor::ui {
namespace {

[[nodiscard]] bool valid_font_path(std::string_view path) noexcept {
    if (path.empty()) {
        return false;
    }
    std::size_t pos = 0;
    while (pos < path.size()) {
        const auto start = pos;
        const auto codepoint = base::text::decode_utf8_next(path, pos);
        if (codepoint == 0 ||
            (codepoint == base::text::kReplacementCodePoint && pos - start == 1)) {
            return false;
        }
    }
    return true;
}

// The C++ stream opens the native path, including wide paths on Windows.
// FreeType reads font tables from it on demand.
struct FontStream : FT_StreamRec {
    std::ifstream file;

    [[nodiscard]] bool open(const std::filesystem::path& path) noexcept {
        file.open(path, std::ios::binary | std::ios::ate);
        if (!file) {
            return false;
        }
        const auto bytes = static_cast<std::streamoff>(file.tellg());
        if (!std::in_range<unsigned long>(bytes)) {
            return false;
        }
        size = static_cast<unsigned long>(bytes);
        read = &read_at;
        return true;
    }

    static unsigned long read_at(FT_Stream stream, unsigned long offset, unsigned char* buffer,
                                 unsigned long count) noexcept {
        if (count == 0) {
            return offset > stream->size ? 1 : 0;
        }
        if (offset >= stream->size) {
            return 0;
        }
        count = std::min(count, stream->size - offset);
        if (!std::in_range<std::streamsize>(count)) {
            return 0;
        }
        auto& input = static_cast<FontStream*>(stream)->file;
        input.clear();
        input.seekg(static_cast<std::streamoff>(offset));
        input.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(count));
        return static_cast<unsigned long>(input.gcount());
    }
};

[[nodiscard]] int font_weight(FT_Face face) noexcept {
    const auto* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(face, ft_sfnt_os2));
    if (os2 != nullptr && os2->usWeightClass >= 1 && os2->usWeightClass <= 1000) {
        return os2->usWeightClass;
    }
    const auto flags = static_cast<unsigned long>(face->style_flags);
    return (flags & static_cast<unsigned long>(FT_STYLE_FLAG_BOLD)) != 0 ? 700 : 400;
}

} // namespace

struct FontDatabase::Impl::Face {
    Face() noexcept = default;
    FontStream stream{};
    FT_Face handle = nullptr;
    std::string family;
    int weight = 400;
    unsigned active_pixels = 0;

    ~Face() {
        if (handle != nullptr) {
            FT_Done_Face(handle);
        }
    }

    [[nodiscard]] bool activate(unsigned pixels) noexcept {
        if (active_pixels != pixels) {
            if (FT_Set_Pixel_Sizes(handle, 0, pixels) != FT_Err_Ok) {
                return false;
            }
            active_pixels = pixels;
        }
        return true;
    }

    [[nodiscard]] FT_GlyphSlot outline(unsigned pixels, std::uint32_t id) noexcept {
        if (!activate(pixels) || FT_Load_Glyph(handle, id, FT_LOAD_NO_BITMAP) != FT_Err_Ok ||
            handle->glyph->format != FT_GLYPH_FORMAT_OUTLINE) {
            return nullptr;
        }
        return handle->glyph;
    }
};

FontDatabase::Impl::Impl(std::size_t budget) noexcept : cache_budget{budget} {
    if (FT_Init_FreeType(&library) != FT_Err_Ok) {
        library = nullptr;
    }
}

FontDatabase::Impl::~Impl() {
    faces.clear();
    if (library != nullptr) {
        FT_Done_FreeType(library);
    }
}

std::size_t FontDatabase::Impl::CachedGlyph::bytes() const noexcept {
    return sizeof(CachedGlyph) + coverage.get_deleter().bytes;
}

FontDatabase::Impl::RasterGlyph FontDatabase::Impl::CachedGlyph::raster() const noexcept {
    const draw::CoverageBitmap mask{
        .size = size,
        .pixels = coverage.get(),
        .stride = size.w,
    };
    return {.offset = offset, .mask = mask};
}

FontDatabase::FontDatabase(std::size_t cache_bytes) noexcept
    : impl_{std::make_shared<Impl>(cache_bytes)} {}

FontDatabase::~FontDatabase() = default;

bool FontDatabase::supports_file_loading() noexcept {
    return true;
}

std::expected<std::string, FontLoadError>
FontDatabase::add_file(std::string_view path, std::string_view family,
                       std::uint16_t face_index) noexcept {
    if (impl_->library == nullptr) {
        return std::unexpected(FontLoadError::LibraryUnavailable);
    }
    if (!valid_font_path(path)) {
        return std::unexpected(FontLoadError::FileUnreadable);
    }
    auto face = base::try_make_host<Impl::Face>();
    if (!face) {
        return std::unexpected(FontLoadError::OutOfMemory);
    }
    const std::u8string utf8{path.begin(), path.end()};
    if (!face->stream.open(std::filesystem::path{utf8})) {
        return std::unexpected(FontLoadError::FileUnreadable);
    }

    FT_Open_Args args{};
    args.flags = FT_OPEN_STREAM;
    args.stream = &face->stream;
    if (FT_Open_Face(impl_->library, &args, face_index, &face->handle) != FT_Err_Ok) {
        return std::unexpected(FontLoadError::FaceUnavailable);
    }
    if (!FT_IS_SCALABLE(face->handle) ||
        FT_Select_Charmap(face->handle, FT_ENCODING_UNICODE) != FT_Err_Ok) {
        return std::unexpected(FontLoadError::UnsupportedFace);
    }

    const char* name = face->handle->family_name;
    if (family.empty()) {
        if (name == nullptr || *name == '\0') {
            return std::unexpected(FontLoadError::UnsupportedFace);
        }
        family = name;
    }
    face->family = family;
    face->weight = font_weight(face->handle);
    impl_->faces.push_back(std::move(face));
    return std::string{family};
}

void FontDatabase::set_default_family(std::string_view family) noexcept {
    impl_->default_family = family;
}

void FontDatabase::set_fallback_families(std::span<const std::string_view> families) noexcept {
    impl_->fallback_families.assign(families.begin(), families.end());
}

std::size_t FontDatabase::cached_glyph_bytes() const noexcept {
    return impl_->cache_bytes;
}

std::optional<std::size_t> FontDatabase::Impl::match(std::string_view family,
                                                     int weight) const noexcept {
    std::optional<std::size_t> best;
    int distance = std::numeric_limits<int>::max();
    for (std::size_t index = 0; index < faces.size(); ++index) {
        const auto& face = *faces[index];
        const int difference = std::abs(face.weight - weight);
        if (face.family == family && difference < distance) {
            best = index;
            distance = difference;
        }
    }
    return best;
}

std::vector<std::size_t> FontDatabase::Impl::resolve(const Font& font) const noexcept {
    if (faces.empty()) {
        return {};
    }
    const int weight = std::clamp(font.weight, 1, 1000);
    auto primary = match(font.family, weight);
    if (!primary) {
        primary = match(default_family, weight);
    }
    if (!primary) {
        primary = match(faces.front()->family, weight);
    }
    std::vector<std::size_t> ordered{primary.value_or(0)};
    for (const auto& fallback : fallback_families) {
        const auto face = match(fallback, weight);
        if (face && std::ranges::find(ordered, *face) == ordered.end()) {
            ordered.push_back(*face);
        }
    }
    return ordered;
}

std::string_view FontDatabase::Impl::family(std::size_t face) const noexcept {
    return faces[face]->family;
}

FontDatabase::Impl::LineMetrics FontDatabase::Impl::line_metrics(std::size_t face,
                                                                 unsigned pixels) const noexcept {
    const auto& selected = faces[face];
    if (!selected->activate(pixels)) {
        return {};
    }
    const auto& metrics = selected->handle->size->metrics;
    const int ascent = std::max(0, ceil_pixels(metrics.ascender));
    const int below_baseline =
        std::max({0, -floor_pixels(metrics.descender), ceil_pixels(metrics.height) - ascent});
    return {.ascent = ascent, .below_baseline = below_baseline};
}

std::uint32_t FontDatabase::Impl::glyph_index(std::size_t face,
                                              std::uint32_t codepoint) const noexcept {
    return FT_Get_Char_Index(faces[face]->handle, codepoint);
}

std::optional<FontDatabase::Impl::GlyphMetrics>
FontDatabase::Impl::metrics(GlyphKey key) const noexcept {
    const auto* slot = faces[key.face]->outline(key.pixels, key.glyph);
    if (slot == nullptr) {
        return std::nullopt;
    }

    GlyphMetrics metrics{.advance_26_6 = slot->advance.x, .ink = {}};
    if (slot->outline.n_points != 0) {
        FT_BBox box{};
        FT_Outline_Get_CBox(&slot->outline, &box);
        const int left = floor_pixels(box.xMin);
        const int top = -ceil_pixels(box.yMax);
        metrics.ink = {
            .pos = {left, top},
            .size = {.w = ceil_pixels(box.xMax) - left, .h = -floor_pixels(box.yMin) - top},
        };
    }
    return metrics;
}

std::optional<FontDatabase::Impl::RasterGlyph> FontDatabase::Impl::raster(GlyphKey key) noexcept {
    if (const auto cached = cached_indices.find(key); cached != cached_indices.end()) {
        cache.splice(cache.begin(), cache, cached->second);
        return cached->second->raster();
    }

    auto* const slot = faces[key.face]->outline(key.pixels, key.glyph);
    if (slot == nullptr || FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != FT_Err_Ok) {
        return std::nullopt;
    }
    const auto& bitmap = slot->bitmap;
    if (bitmap.width == 0 || bitmap.rows == 0 || bitmap.pixel_mode != FT_PIXEL_MODE_GRAY ||
        bitmap.buffer == nullptr || !std::in_range<int>(bitmap.width) ||
        !std::in_range<int>(bitmap.rows)) {
        return std::nullopt;
    }
    const auto stride = static_cast<std::ptrdiff_t>(bitmap.pitch);
    const auto* top = bitmap.buffer;
    if (stride < 0) {
        top -= (static_cast<std::ptrdiff_t>(bitmap.rows) - 1) * stride;
    }
    const RasterGlyph glyph{
        .offset = {slot->bitmap_left, -slot->bitmap_top},
        .mask =
            {
                .size = {.w = static_cast<int>(bitmap.width), .h = static_cast<int>(bitmap.rows)},
                .pixels = top,
                .stride = stride,
            },
    };
    return remember(key, glyph);
}

FontDatabase::Impl::RasterGlyph FontDatabase::Impl::remember(GlyphKey key,
                                                             RasterGlyph glyph) noexcept {
    const auto width = static_cast<std::size_t>(glyph.mask.size.w);
    const auto rows = static_cast<std::size_t>(glyph.mask.size.h);
    if (cache_budget < sizeof(CachedGlyph) || width > (cache_budget - sizeof(CachedGlyph)) / rows) {
        return glyph;
    }

    const auto pixels = width * rows;
    const auto bytes = pixels + sizeof(CachedGlyph);
    while (cache_bytes > cache_budget - bytes) {
        cached_indices.erase(cache.back().key);
        cache_bytes -= cache.back().bytes();
        cache.pop_back();
    }
    auto coverage = base::try_host_buffer<std::uint8_t>(pixels);
    if (!coverage) {
        // The face's raster stays valid until the next glyph load. Paint
        // directly on a cache miss rather than dropping the character.
        return glyph;
    }
    const auto& entry =
        cache.emplace_front(key, glyph.offset, glyph.mask.size, std::move(coverage));
    auto* dest = entry.coverage.get();
    for (int y = 0; y < glyph.mask.size.h; ++y) {
        dest = std::ranges::copy(glyph.mask.row(y), dest).out;
    }
    cached_indices.emplace(key, cache.begin());
    cache_bytes += bytes;
    return entry.raster();
}

} // namespace visor::ui
