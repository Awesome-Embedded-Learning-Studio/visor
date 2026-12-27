#include "visor/ui/widgets/confirm_dialog/confirm_dialog.hpp"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/style/control_style.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/popup_layer/popup_layer.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

ConfirmDialog::ConfirmDialog(PopupLayer& layer, const draw::MonoFont& font) noexcept
    : Widget{{}}, layer_{layer}, font_{font} {}

bool ConfirmDialog::open(std::string_view message, int scale, std::string_view confirm,
                         std::string_view cancel) noexcept {
    const auto screen = layer_.bounds();
    if (screen.size.w < 2 || screen.size.h < 1 || !layer_.open_modal(this, false)) {
        return false;
    }
    message_ = message;
    confirm_ = confirm;
    cancel_ = cancel;
    selected_ = Choice::Confirm;
    relayout(scale);
    return true;
}

bool ConfirmDialog::is_open() const noexcept {
    return layer_.content() == this;
}

void ConfirmDialog::set_on_result(ResultHandler handler, void* context) noexcept {
    on_result_ = handler;
    context_ = context;
}

void ConfirmDialog::relayout(int scale) noexcept {
    if (!is_open()) {
        return;
    }
    pressed_ = Choice::Idle;
    const auto screen = layer_.bounds();
    if (screen.size.w < 2 || screen.size.h < 1) {
        message_box_ = {};
        confirm_box_ = {};
        cancel_box_ = {};
        set_bounds({});
        return;
    }
    const auto question = draw::measure_text(font_, message_, 1);
    const int line = static_cast<int>(font_.line_height);
    const std::int64_t widest =
        std::max(draw::measure_text(font_, confirm_, 1).w, draw::measure_text(font_, cancel_, 1).w);
    scale_ = std::clamp(scale, 1, std::max(1, screen.size.h / (line + 8)));
    constexpr int gap = 6;
    constexpr std::int64_t gutters = 3LL * gap;
    const auto natural_w =
        std::max<std::int64_t>({108, question.w + (2LL * gap), (2 * (widest + 10)) + gutters});
    const auto natural_h = static_cast<std::int64_t>(question.h) + line + 8 + gutters;
    const int w = static_cast<int>(std::min<std::int64_t>(screen.size.w, natural_w * scale_));
    const int h = static_cast<int>(std::min<std::int64_t>(screen.size.h, natural_h * scale_));
    const int x = screen.pos.x + ((screen.size.w - w) / 2);
    const int y = screen.pos.y + ((screen.size.h - h) / 2);
    set_bounds({.pos = {x, y}, .size = {.w = w, .h = h}});

    // Shrink the gutters on small screens, reserving at least a pixel for each
    // button. The message cannot extend into either hit target.
    const int free_height = h - ((line + 8) * scale_) - (line * scale_);
    const int pad = std::min({gap * scale_, (w - 2) / 3, std::max(0, free_height / 3)});
    const int button_w = (w - (3 * pad)) / 2;
    const int button_h = std::min((line + 8) * scale_, h - (3 * pad));
    const int button_y = y + (h - pad - button_h);
    message_box_ = {
        .pos = {x + pad, y + pad},
        .size = {.w = w - (2 * pad), .h = h - (3 * pad) - button_h},
    };
    confirm_box_ = {.pos = {x + pad, button_y}, .size = {.w = button_w, .h = button_h}};
    cancel_box_ = {.pos = {x + (w - pad - button_w), button_y}, .size = confirm_box_.size};
    invalidate(bounds());
}

base::RectI ConfirmDialog::confirm_bounds() const noexcept {
    return is_open() ? confirm_box_ : base::RectI{};
}

base::RectI ConfirmDialog::cancel_bounds() const noexcept {
    return is_open() ? cancel_box_ : base::RectI{};
}

ConfirmDialog::Choice ConfirmDialog::choice_at(base::PointI at) const noexcept {
    if (confirm_bounds().contains(at)) {
        return Choice::Confirm;
    }
    return cancel_bounds().contains(at) ? Choice::Cancel : Choice::Idle;
}

void ConfirmDialog::on_pointer_down(base::PointI at,
                                    [[maybe_unused]] host::Modifiers modifiers) noexcept {
    pressed_ = choice_at(at);
    if (pressed_ != Choice::Idle) {
        selected_ = pressed_;
        invalidate(bounds());
    }
}

void ConfirmDialog::on_pointer_cancel() noexcept {
    if (pressed_ != Choice::Idle) {
        pressed_ = Choice::Idle;
        invalidate(bounds());
    }
}

void ConfirmDialog::on_pointer_up(base::PointI at) noexcept {
    const auto pressed = std::exchange(pressed_, Choice::Idle);
    if (pressed != Choice::Idle && pressed == choice_at(at)) {
        answer(pressed);
    } else if (pressed != Choice::Idle) {
        invalidate(bounds());
    }
}

void ConfirmDialog::on_key_down(std::uint32_t code,
                                [[maybe_unused]] host::Modifiers modifiers) noexcept {
    if (!is_open()) {
        return;
    }
    if (code == host::kKeyEscape) {
        answer(Choice::Cancel);
    } else if (code == host::kKeyEnter) {
        answer(selected_);
    } else if (code == host::kKeyLeft || code == host::kKeyRight) {
        pressed_ = Choice::Idle;
        selected_ = code == host::kKeyLeft ? Choice::Confirm : Choice::Cancel;
        invalidate(bounds());
    }
}

void ConfirmDialog::answer(Choice choice) noexcept {
    if (is_open() && layer_.close() == this && on_result_ != nullptr) {
        on_result_(*this, choice == Choice::Confirm, context_);
    }
}

void ConfirmDialog::draw_button(const Painter& painter, Choice choice) const noexcept {
    using canvas::ColorRole;
    const bool solid = selected_ == choice && pressed_ != choice;
    const auto area = choice == Choice::Confirm ? confirm_box_ : cancel_box_;
    const auto text = choice == Choice::Confirm ? confirm_ : cancel_;
    const auto corners = effective_theme().corner_radius;
    if (solid) {
        painter.fill_rounded(area, ColorRole::Accent, corners);
    } else {
        paint_outline(painter, area, pressed_ == choice ? ColorRole::Accent : ColorRole::Border,
                      ColorRole::Background, corners);
    }
    const auto size = draw::measure_text(font_, text, scale_);
    const base::PointI at{area.pos.x + std::max(1, (area.size.w - size.w) / 2),
                          area.pos.y + ((area.size.h - size.h) / 2)};
    draw_text_clipped(painter, base::inset(area, 1), at, font_, text,
                      solid ? ColorRole::OnAccent : ColorRole::Foreground, scale_);
}

void ConfirmDialog::on_draw(const Painter& painter) const noexcept {
    if (!is_open() || bounds().is_empty()) {
        return;
    }
    paint_outline(painter, bounds(), canvas::ColorRole::Border, canvas::ColorRole::Background);
    draw_text_clipped(painter, message_box_, message_box_.pos, font_, message_,
                      canvas::ColorRole::Foreground, scale_);
    draw_button(painter, Choice::Confirm);
    draw_button(painter, Choice::Cancel);
}

} // namespace visor::ui
