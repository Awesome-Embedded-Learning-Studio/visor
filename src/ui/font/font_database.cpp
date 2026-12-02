#include "visor/ui/font/font.hpp"

#include <cstddef>

namespace visor::ui {

FontDatabase::FontDatabase(const draw::MonoFont& bitmap_fallback, std::size_t cache_bytes) noexcept
    : FontDatabase{cache_bytes} {
    bitmap_fallback_ = &bitmap_fallback;
}

} // namespace visor::ui
