#include "visor/ui/widgets/textbox/textbox.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/style/control_style.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

TextBox::TextBox(base::RectI bounds, const draw::MonoFont& font, canvas::ColorRole role) noexcept
    : Widget{bounds}, role_{role}, font_{&font} {}

TextBox::TextBox(base::RectI bounds, const draw::MonoFont& font, PathBuffer& checkpoint,
                 canvas::ColorRole role) noexcept
    : TextBox{bounds, font, role} {
    checkpoint_ = &checkpoint;
}

std::string_view TextBox::text() const noexcept {
    return {chars_.data(), length_};
}

void TextBox::save_checkpoint() noexcept {
    if (checkpoint_ != nullptr) {
        std::ranges::copy(text(), checkpoint_->begin());
        checkpoint_length_ = length_;
        overflowed_ = false;
    }
}

bool TextBox::set_text(std::string_view text) noexcept {
    const bool fits = text.size() <= kTextBoxCapacity;
    if (!fits && checkpoint_ != nullptr) {
        return false;
    }
    const auto next = text.substr(0, kTextBoxCapacity);
    if (next == this->text()) {
        save_checkpoint();
        return fits;
    }
    // The caller can pass a subview of this editor's own text, so the move
    // form (overlap-safe, the same vocabulary DatabaseText uses) does the
    // copy byte by byte.
    std::char_traits<char>::move(chars_.data(), next.data(), next.size());
    length_ = static_cast<std::uint8_t>(next.size());
    caret_ = length_;
    save_checkpoint();
    fit_window();
    invalidate(bounds());
    changed();
    return fits;
}

void TextBox::set_scale(int scale) noexcept {
    const auto next = static_cast<std::uint8_t>(std::clamp(scale, 1, 255));
    if (next != scale_) {
        scale_ = next;
        fit_window();
        invalidate(bounds());
    }
}

void TextBox::set_on_change(TextHandler handler, void* context) noexcept {
    on_change_ = handler;
    change_context_ = context;
}

void TextBox::set_on_submit(TextHandler handler, void* context) noexcept {
    on_submit_ = handler;
    submit_context_ = context;
}

int TextBox::caret_offset(std::size_t from) const noexcept {
    const std::string_view prefix{chars_.data() + from, caret_ - from};
    return draw::measure_text(*font_, prefix, scale_).w;
}

void TextBox::fit_window() noexcept {
    const int reserved = ((2 * kPadding) + kCaretWidth) * scale_;
    const int room = std::max(bounds().size.w, reserved) - reserved;
    // Escape or replacement can move the caret left of the entire old view.
    first_visible_ = std::min(first_visible_, caret_);
    while (first_visible_ < caret_ && caret_offset(first_visible_) > room) {
        ++first_visible_;
    }
    // Pull back symmetrically: deletion may have moved the caret left of the
    // window, and the run before the caret gets to come back too -- as much
    // of it as fits, the same budget the forward slide spends.
    while (first_visible_ > 0 && caret_offset(first_visible_ - 1) <= room) {
        --first_visible_;
    }
}

void TextBox::changed() noexcept {
    if (on_change_ != nullptr) {
        on_change_(*this, change_context_);
    }
}

void TextBox::on_key_down(std::uint32_t code, [[maybe_unused]] host::Modifiers modifiers) noexcept {
    if (code >= 0x20 && code <= 0x7e) {
        if (length_ == kTextBoxCapacity) {
            overflowed_ = checkpoint_ != nullptr;
            return;
        }
        // Insert at the caret: the tail steps right one byte at a time, no
        // memmove, no vocabulary the freestanding world cannot carry.
        for (std::size_t i = length_; i > caret_; --i) {
            chars_[i] = chars_[i - 1];
        }
        chars_[caret_] = static_cast<char>(code);
        ++length_;
        ++caret_;
        fit_window();
        invalidate(bounds());
        changed();
        return;
    }
    if (code == host::kKeyBackspace && caret_ > 0) {
        --caret_;
        for (std::size_t i = caret_; i + 1 < length_; ++i) {
            chars_[i] = chars_[i + 1];
        }
        --length_;
        overflowed_ = false;
        fit_window();
        invalidate(bounds());
        changed();
        return;
    }
    if (code == host::kKeyLeft && caret_ > 0) {
        --caret_;
        fit_window();
        invalidate(bounds()); // the caret moved, the pixels owe
        return;
    }
    if (code == host::kKeyRight && caret_ < length_) {
        ++caret_;
        fit_window();
        invalidate(bounds());
        return;
    }
    if (code == host::kKeyEscape && checkpoint_ != nullptr) {
        set_text({checkpoint_->data(), checkpoint_length_});
        return;
    }
    if (code == host::kKeyEnter && !enter_held_) {
        enter_held_ = true;
        if (overflowed_) {
            return;
        }
        save_checkpoint();
        if (on_submit_ != nullptr) {
            on_submit_(*this, submit_context_);
        }
        return;
    }
    // Up, Down and every host-private code: a single line has no use for
    // them, and the honest editor ignores what it cannot name.
}

void TextBox::on_key_up(std::uint32_t code, [[maybe_unused]] host::Modifiers modifiers) noexcept {
    if (code == host::kKeyEnter) {
        enter_held_ = false;
    }
}

void TextBox::on_draw(const Painter& painter) const noexcept {
    const auto ground = canvas::ColorRole::Background;
    const auto corners = effective_theme().corner_radius;
    paint_outline(painter, bounds(), canvas::ColorRole::Border, ground, corners);
    const auto content = base::inset(bounds(), kPadding * scale_);
    if (content.is_empty()) {
        return;
    }
    const int height = std::min(content.size.h, static_cast<int>(font_->line_height) * scale_);
    const base::PointI at{content.pos.x, content.pos.y + ((content.size.h - height) / 2)};
    const std::string_view visible{chars_.data() + first_visible_,
                                   static_cast<std::size_t>(length_ - first_visible_)};
    draw_text_clipped(painter, content, at, *font_, visible, role_, scale_);
    if (focused()) {
        const int width = std::min(kCaretWidth * scale_, content.size.w);
        const int x =
            content.pos.x + std::min(caret_offset(first_visible_), content.size.w - width);
        painter.fill(
            base::RectI{
                .pos = {x, at.y},
                .size = {.w = width, .h = height},
            },
            role_);
    }
}

} // namespace visor::ui
