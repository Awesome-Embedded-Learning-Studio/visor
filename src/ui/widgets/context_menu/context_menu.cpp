#include "visor/ui/widgets/context_menu/context_menu.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/style/control_style.hpp"
#include "visor/ui/widgets/popup_layer/popup_layer.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

ContextMenu::ContextMenu(PopupLayer& layer, const draw::MonoFont& font) noexcept
    : Widget{{}}, layer_{layer}, font_{font} {}

bool ContextMenu::open(base::PointI anchor, std::span<const Item> items, int scale) noexcept {
    if (items.empty() || !std::in_range<int>(items.size()) || layer_.bounds().is_empty() ||
        !layer_.open_modal(this)) {
        return false;
    }
    anchor_ = anchor;
    items_ = items;
    first_ = 0;
    highlighted_ = -1;
    relayout(scale);
    step(1);
    return true;
}

bool ContextMenu::is_open() const noexcept {
    return layer_.content() == this;
}

void ContextMenu::set_on_activate(ActivateHandler handler, void* context) noexcept {
    on_activate_ = handler;
    context_ = context;
}

void ContextMenu::relayout(int scale) noexcept {
    if (!is_open()) {
        return;
    }
    pressed_ = -1;
    const auto screen = layer_.bounds();
    if (screen.is_empty()) {
        visible_rows_ = 0;
        set_bounds({});
        return;
    }
    // Reserve space for at least one row. On very small screens the frame
    // shrinks before the text is clipped, so the row stays clickable.
    const int line = static_cast<int>(font_.line_height);
    scale_ = std::clamp(scale, 1, std::max(1, screen.size.h / (line + 12)));
    const int margin = std::min({2 * scale_, (screen.size.h - 1) / 2, (screen.size.w - 1) / 2});
    const int space = screen.size.h - (2 * margin);
    row_height_ = std::min(space, (line + 8) * scale_);
    visible_rows_ = std::min(static_cast<int>(items_.size()), space / row_height_);
    const int height = (visible_rows_ * row_height_) + (2 * margin);
    int widest = 0;
    for (const Item& item : items_) {
        widest = std::max(widest, draw::measure_text(font_, item.label, 1).w);
    }
    const int width = static_cast<int>(
        std::min<std::int64_t>(screen.size.w, (static_cast<std::int64_t>(widest) + 16) * scale_));
    const int x = std::clamp(anchor_.x, screen.pos.x, screen.pos.x + (screen.size.w - width));
    const int y = std::clamp(anchor_.y, screen.pos.y, screen.pos.y + (screen.size.h - height));
    set_bounds({.pos = {x, y}, .size = {.w = width, .h = height}});
    reveal();
    invalidate(bounds());
}

void ContextMenu::reveal() noexcept {
    first_ = std::min(first_, static_cast<int>(items_.size()) - visible_rows_);
    if (highlighted_ >= 0 && visible_rows_ > 0) {
        first_ = std::clamp(first_, highlighted_ - visible_rows_ + 1, highlighted_);
    }
}

base::RectI ContextMenu::item_bounds(std::size_t index) const noexcept {
    if (!is_open() || std::cmp_less(index, first_) ||
        std::cmp_greater_equal(index, first_ + visible_rows_)) {
        return {};
    }
    const int margin = (bounds().size.h - (visible_rows_ * row_height_)) / 2;
    auto row = base::inset(bounds(), margin);
    row.pos.y += (static_cast<int>(index) - first_) * row_height_;
    row.size.h = row_height_;
    return row;
}

int ContextMenu::enabled_at(base::PointI at) const noexcept {
    const auto top = item_bounds(static_cast<std::size_t>(first_));
    if (top.is_empty() || !bounds().contains(at) || at.y < top.pos.y) {
        return -1;
    }
    const int row = (at.y - top.pos.y) / row_height_;
    if (row >= visible_rows_) {
        return -1;
    }
    const int index = first_ + row;
    const auto slot = static_cast<std::size_t>(index);
    return item_bounds(slot).contains(at) && items_[slot].enabled ? index : -1;
}

void ContextMenu::on_pointer_move(base::PointI at) noexcept {
    const int index = enabled_at(at);
    if (index != highlighted_) {
        highlighted_ = index;
        invalidate(bounds());
    }
}

void ContextMenu::on_pointer_down(base::PointI at,
                                  [[maybe_unused]] host::Modifiers modifiers) noexcept {
    on_pointer_move(at);
    pressed_ = highlighted_;
}

void ContextMenu::on_pointer_up(base::PointI at) noexcept {
    const int pressed = std::exchange(pressed_, -1);
    if (pressed >= 0 && enabled_at(at) == pressed) {
        activate(pressed);
    }
}

void ContextMenu::on_pointer_wheel(const host::PointerWheel& wheel) noexcept {
    if (!is_open() || visible_rows_ == 0) {
        return;
    }
    const auto next = std::clamp<std::int64_t>(static_cast<std::int64_t>(first_) + wheel.dy, 0,
                                               static_cast<int>(items_.size()) - visible_rows_);
    if (first_ != next) {
        pressed_ = -1;
        first_ = static_cast<int>(next);
        highlighted_ = enabled_at(wheel.pos);
        invalidate(bounds());
    }
}

void ContextMenu::step(int direction) noexcept {
    const int edge = direction > 0 ? first_ : first_ + visible_rows_ - 1;
    const int start = highlighted_ < 0 ? edge : highlighted_ + direction;
    for (int row = start; row >= 0 && std::cmp_less(row, items_.size()); row += direction) {
        if (items_[static_cast<std::size_t>(row)].enabled) {
            highlighted_ = row;
            reveal();
            invalidate(bounds());
            return;
        }
    }
}

void ContextMenu::activate(int index) noexcept {
    if (index < 0 || !is_open()) {
        return;
    }
    const auto slot = static_cast<std::size_t>(index);
    if (items_[slot].enabled && layer_.close() == this && on_activate_ != nullptr) {
        on_activate_(*this, slot, context_);
    }
}

void ContextMenu::on_key_down(std::uint32_t code,
                              [[maybe_unused]] host::Modifiers modifiers) noexcept {
    if (!is_open()) {
        return;
    }
    if (code == host::kKeyEscape) {
        static_cast<void>(layer_.close());
    } else if (code == host::kKeyEnter) {
        activate(highlighted_);
    } else if (code == host::kKeyUp || code == host::kKeyDown) {
        pressed_ = -1;
        step(code == host::kKeyUp ? -1 : 1);
    }
}

void ContextMenu::on_draw(const Painter& painter) const noexcept {
    if (!is_open() || bounds().is_empty()) {
        return;
    }
    using canvas::ColorRole;
    paint_outline(painter, bounds(), ColorRole::Border, ColorRole::Background);
    for (int i = first_; i < first_ + visible_rows_; ++i) {
        const auto index = static_cast<std::size_t>(i);
        const auto row = item_bounds(index);
        auto role = ColorRole::Foreground;
        if (!items_[index].enabled) {
            role = ColorRole::Disabled;
            // Mono palettes may map Disabled and Foreground to the same ink.
            const base::RectI mark{
                .pos = {row.pos.x + scale_, row.pos.y + (row.size.h / 2)},
                .size = {.w = 3 * scale_, .h = scale_},
            };
            painter.fill(base::intersect(row, mark), role);
        } else if (i == highlighted_) {
            painter.fill(row, ColorRole::Accent);
            role = ColorRole::OnAccent;
        }
        const int offset = (row_height_ - (static_cast<int>(font_.line_height) * scale_)) / 2;
        draw_text_clipped(painter, row, {row.pos.x + (6 * scale_), row.pos.y + offset}, font_,
                          items_[index].label, role, scale_);
    }
}

} // namespace visor::ui
