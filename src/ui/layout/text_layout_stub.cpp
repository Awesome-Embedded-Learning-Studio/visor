#include "visor/ui/layout/text_layout.hpp"

#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/font.hpp"

namespace visor::ui {

void TextLayout::layout_outline(const FontDatabase& /*fonts*/, const Font& /*font*/,
                                std::string_view /*text*/, double /*device_scale*/) noexcept {}

void TextLayout::draw_outline(const Painter& /*painter*/, base::PointI /*origin*/,
                              canvas::ColorRole /*role*/) const noexcept {}

} // namespace visor::ui
