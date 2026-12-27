#include "visor/ui/widgets/scroll_view/scroll_view.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/painter/clipped_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace visor::ui {
namespace {

using Wide = std::int64_t;

[[nodiscard]] int limited(Wide value, int maximum) noexcept {
    return static_cast<int>(std::clamp<Wide>(value, 0, maximum));
}

} // namespace

ScrollView::ScrollView(base::RectI bounds, int content_height, int scale) noexcept
    : Widget{bounds}, height_{std::max(0, content_height)}, scale_{std::clamp(scale, 1, 255)} {}

int ScrollView::max_scroll_offset() const noexcept {
    return bounds().is_empty() ? 0 : std::max(0, height_ - bounds().size.h);
}

void ScrollView::on_bounds_changed() noexcept {
    grab_ = -1;
    offset_ = std::min(offset_, max_scroll_offset());
}

void ScrollView::set_content_height(int height) noexcept {
    height = std::max(0, height);
    if (height_ != height) {
        height_ = height;
        ScrollView::on_bounds_changed();
        invalidate(bounds());
    }
}

void ScrollView::set_scale(int scale) noexcept {
    scale = std::clamp(scale, 1, 255);
    if (scale_ != scale) {
        scale_ = scale;
        grab_ = -1;
        invalidate(bounds());
    }
}

void ScrollView::set_scroll_offset(int offset) noexcept {
    offset = std::clamp(offset, 0, max_scroll_offset());
    if (offset_ != offset) {
        offset_ = offset;
        invalidate(bounds());
    }
}

base::RectI ScrollView::viewport() const noexcept {
    auto area = bounds();
    if (max_scroll_offset() > 0) {
        // Never sacrifice the last column of content in a narrow window.
        area.size.w = std::max(1, area.size.w - (8 * scale_));
    }
    return area;
}

base::RectI ScrollView::track() const noexcept {
    const auto area = viewport();
    if (area.size.w == bounds().size.w) {
        return {};
    }
    return {
        .pos = {area.pos.x + area.size.w, area.pos.y},
        .size = {.w = bounds().size.w - area.size.w, .h = area.size.h},
    };
}

base::RectI ScrollView::thumb_bounds() const noexcept {
    auto thumb = track();
    if (thumb.is_empty()) {
        return {};
    }
    const int length = thumb.size.h;
    const int proportional = static_cast<int>(Wide{length} * length / height_);
    const int minimum = std::min(8 * scale_, std::max(1, length / 2));
    thumb.size.h = std::max(minimum, proportional);
    const int travel = length - thumb.size.h;
    thumb.pos.y += static_cast<int>(Wide{offset_} * travel / max_scroll_offset());
    return thumb;
}

std::optional<base::PointI> ScrollView::content_at(base::PointI at) const noexcept {
    const auto area = viewport();
    if (!visible() || area.is_empty() || !area.contains(at)) {
        return std::nullopt;
    }
    const auto local = at - area.pos + base::PointI{0, offset_};
    if (local.y >= height_) {
        return std::nullopt;
    }
    return local;
}

void ScrollView::on_pointer_down(base::PointI at, host::Modifiers modifiers) noexcept {
    grab_ = -1;
    if (const auto point = content_at(at)) {
        on_content_down(*point, modifiers);
    } else if (visible() && track().contains(at)) {
        const auto thumb = thumb_bounds();
        if (thumb.contains(at)) {
            grab_ = at.y - thumb.pos.y;
        } else {
            const int page = bounds().size.h;
            const int step = at.y < thumb.pos.y ? -page : page;
            set_scroll_offset(offset_ + step);
        }
    }
}

void ScrollView::on_pointer_move(base::PointI at) noexcept {
    if (grab_ < 0) {
        return;
    }
    const auto thumb = thumb_bounds();
    const int travel = bounds().size.h - thumb.size.h;
    const Wide requested = Wide{at.y} - bounds().pos.y - grab_;
    // A click without motion must not quantize a high-resolution scroll offset.
    // Test before clamping: dragging past the first pixel must still reach zero.
    if (travel > 0 && requested != thumb.pos.y - bounds().pos.y) {
        const Wide top = limited(requested, travel);
        const Wide pixels = top * max_scroll_offset();
        set_scroll_offset(static_cast<int>((pixels + travel - 1) / travel));
    }
}

void ScrollView::on_pointer_up(base::PointI at) noexcept {
    on_pointer_move(at);
    grab_ = -1;
}

void ScrollView::on_pointer_wheel(const host::PointerWheel& wheel) noexcept {
    if (visible() && !bounds().is_empty() && bounds().contains(wheel.pos) && wheel.dy != 0) {
        const Wide next = offset_ + (Wide{wheel.dy} * wheel_step());
        set_scroll_offset(limited(next, max_scroll_offset()));
    }
}

void ScrollView::on_draw(const Painter& painter) const noexcept {
    if (bounds().is_empty()) {
        return;
    }
    using canvas::ColorRole;
    painter.fill(bounds(), ColorRole::Background);
    const auto area = viewport();
    // Separate translations keep even a long document at a negative scene origin
    // representable, and leave the bar fixed when the document moves.
    const ClippedPainter window{painter, area, area.pos};
    const base::RectI page{.size = {.w = area.size.w, .h = std::min(height_, area.size.h)}};
    const ClippedPainter document{window, page, {0, -offset_}};
    if (!document.visible_bounds().value_or(base::RectI{}).is_empty()) {
        draw_content(document);
    }
    const auto bar = track();
    if (!bar.is_empty()) {
        painter.fill({.pos = bar.pos, .size = {.w = 1, .h = bar.size.h}}, ColorRole::Border);
        painter.fill(thumb_bounds(), ColorRole::Muted);
    }
}

} // namespace visor::ui
