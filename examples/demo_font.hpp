/**
 * @file demo_font.hpp
 * @brief The built-in bitmap font used by the example instruments.
 */

#pragma once

#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"

namespace visor::examples {

inline constexpr const draw::MonoFont& kDemoFont = ui::kDefaultBitmapFont;

} // namespace visor::examples
