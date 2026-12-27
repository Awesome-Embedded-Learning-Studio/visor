#include "visor/ui/widgets/list_view/list_view.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/clipped_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/scroll_view/scroll_view.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace visor::ui {

RowView::RowView(base::RectI bounds, const draw::MonoFont& font, int row_height, int scale) noexcept
    : ScrollView{bounds, 0, scale}, font_{&font}, pitch_{std::max(1, row_height)} {}

ListView::ListView(base::RectI bounds, const draw::MonoFont& font, int row_height,
                   int scale) noexcept
    : RowView{bounds, font, row_height, scale} {}

void ListView::set_rows(std::span<const ViewRow> rows) noexcept {
    project(rows, {}, selected());
}

int RowView::visible_count() const noexcept {
    return static_cast<int>(indices_.empty() ? rows_.size() : indices_.size());
}

int RowView::row_height() const noexcept {
    // Keep every row addressable in signed document coordinates. Folding must
    // not change the pitch, so use the source length rather than visible_count.
    constexpr int limit = std::numeric_limits<int>::max();
    return rows_.empty() ? pitch_ : std::min(pitch_, limit / static_cast<int>(rows_.size()));
}

void RowView::set_row_height(int height) noexcept {
    height = std::max(1, height);
    if (pitch_ != height) {
        pitch_ = height;
        reflow(selected_);
    }
}

void RowView::project(std::span<const ViewRow> rows, std::span<const int> indices,
                      int selection) noexcept {
    rows_ = rows.size() <= std::numeric_limits<int>::max() ? rows : std::span<const ViewRow>{};
    indices_ = indices;
    reflow(selection);
}

void RowView::reflow(int selection) noexcept {
    set_content_height(visible_count() * row_height());
    invalidate(bounds());
    select(position_of(selection) < 0 ? -1 : selection);
}

void RowView::on_bounds_changed() noexcept {
    ScrollView::on_bounds_changed();
    select(selected_);
}

int RowView::source_at(int position) const noexcept {
    if (position < 0 || position >= visible_count()) {
        return -1;
    }
    return indices_.empty() ? position : indices_[static_cast<std::size_t>(position)];
}

int RowView::position_of(int index) const noexcept {
    if (index < 0 || static_cast<std::size_t>(index) >= rows_.size()) {
        return -1;
    }
    if (indices_.empty()) {
        return index;
    }
    const auto found = std::ranges::lower_bound(indices_, index);
    return found != indices_.end() && *found == index ? static_cast<int>(found - indices_.begin())
                                                      : -1;
}

int RowView::row_at(base::PointI at) const noexcept {
    const auto point = content_at(at);
    return point ? source_at(point->y / row_height()) : -1;
}

void RowView::set_on_change(SelectHandler handler, void* context) noexcept {
    changed_ = handler;
    context_ = context;
}

void RowView::select(int index) noexcept {
    if (index != -1) {
        const int position = position_of(index);
        if (position < 0) {
            return;
        }
        const int height = row_height();
        const int top = position * height;
        const int page = bounds().size.h;
        if (top < scroll_offset() || page <= height) {
            set_scroll_offset(top);
        } else if (top + height - page > scroll_offset()) {
            set_scroll_offset(top + height - page);
        }
    }
    if (selected_ != index) {
        selected_ = index;
        invalidate(bounds());
        if (changed_ != nullptr) {
            changed_(index, context_);
        }
    }
}

void RowView::on_content_down(base::PointI point, host::Modifiers /*modifiers*/) noexcept {
    select(source_at(point.y / row_height()));
}

void RowView::on_key_down(std::uint32_t code, host::Modifiers /*modifiers*/) noexcept {
    if (visible_count() == 0 || (code != host::kKeyUp && code != host::kKeyDown)) {
        return;
    }
    const int current = position_of(selected_);
    const int next = current + (code == host::kKeyDown ? 1 : -1);
    select(source_at(std::clamp(next, 0, visible_count() - 1)));
}

bool RowView::is_branch(int index) const noexcept {
    if (indices_.empty() || index < 0) {
        return false;
    }
    const auto pos = static_cast<std::size_t>(index);
    return pos + 1 < rows_.size() && rows_[pos + 1].depth > rows_[pos].depth;
}

base::RectI RowView::disclosure(int index) const noexcept {
    const int width = indices_.empty() ? 0 : 10 * scale();
    const auto depth = rows_[static_cast<std::size_t>(index)].depth;
    const auto left = (std::int64_t{2} * scale()) + (std::int64_t{depth} * width);
    const int x =
        static_cast<int>(std::min<std::int64_t>(left, std::numeric_limits<int>::max() - width));
    return {.pos = {x, 0}, .size = {.w = width, .h = row_height()}};
}

void RowView::draw_row(const Painter& painter, int index, base::RectI area) const noexcept {
    using canvas::ColorRole;
    const bool chosen = selected_ == index;
    if (chosen) {
        painter.fill(area, ColorRole::Accent);
    }
    const auto ink = chosen ? ColorRole::OnAccent : ColorRole::Foreground;
    const auto marker = disclosure(index);
    if (marker.pos.x >= area.size.w) {
        return;
    }
    const auto& row = rows_[static_cast<std::size_t>(index)];
    const ClippedPainter local{painter, area, area.pos};
    if (is_branch(index)) {
        const int x = marker.pos.x + scale();
        const int y = area.size.h / 2;
        local.fill({.pos = {x, y}, .size = {.w = 7 * scale(), .h = scale()}}, ink);
        if (!row.expanded) {
            local.fill(
                {
                    .pos = {x + (3 * scale()), y - (3 * scale())},
                    .size = {.w = scale(), .h = 7 * scale()},
                },
                ink);
        }
    }
    const int x = marker.pos.x + marker.size.w;
    if (x < area.size.w) {
        const int height = static_cast<int>(font_->line_height) * scale();
        draw_text(local, {x, (area.size.h - height) / 2}, *font_, row.text, ink, scale());
    }
}

void RowView::draw_content(const Painter& painter) const noexcept {
    const auto clip = painter.visible_bounds().value_or(base::RectI{});
    if (clip.is_empty()) {
        return;
    }
    const int height = row_height();
    const int first = clip.pos.y / height;
    const int last = std::min(visible_count() - 1, (clip.pos.y + clip.size.h - 1) / height);
    const int width = viewport().size.w;
    for (int slot = first; slot <= last; ++slot) {
        draw_row(painter, source_at(slot),
                 {.pos = {0, slot * height}, .size = {.w = width, .h = height}});
    }
}

} // namespace visor::ui
