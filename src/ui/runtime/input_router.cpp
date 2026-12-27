#include "visor/ui/runtime/input_router.hpp"

#include <cstdint>
#include <utility>
#include <variant>

#include "visor/base/geometry/point.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {
namespace {

bool within_click_slop(base::PointI first, base::PointI second) noexcept {
    const std::int64_t dx = static_cast<std::int64_t>(first.x) - second.x;
    const std::int64_t dy = static_cast<std::int64_t>(first.y) - second.y;
    constexpr std::int64_t k_slop = InputRouter::kDoubleClickSlopPx;
    return dx >= -k_slop && dx <= k_slop && dy >= -k_slop && dy <= k_slop;
}

} // namespace

// The root stays alive across callbacks. A modal domain or its content may not.
struct InputRouter::Delivery {
    Widget& root;
    Widget& domain;
    std::uint64_t now_ms;
    bool clock_available;

    [[nodiscard]] bool modal() const noexcept { return &root != &domain; }
};

void InputRouter::sync_capture(Widget& domain) noexcept {
    if (domain.id() != domain_id_) {
        domain_id_ = domain.id();
        has_last_click_ = false;
    }
    if (press_id_ == 0) {
        return;
    }
    // Look up the ID before touching a borrowed pointer. Hiding or detaching
    // clears the widget's capture bit even when the very same object has
    // already been mounted again by the time its old release arrives.
    const auto* owner = domain.find_visible(press_id_);
    if (owner == nullptr || !owner->captured_) {
        press_owner_ = nullptr;
        press_id_ = 0;
        has_last_click_ = false;
    }
}

void InputRouter::deliver(const Delivery& target, const host::PointerDown& word) noexcept {
    if (press_owner_ != nullptr) {
        if (word.button != press_button_) {
            return; // A chord must not steal capture from the original press.
        }
        // Press-only sources can start a new gesture without an intervening up.
        press_owner_->captured_ = false;
        press_owner_->on_pointer_cancel();
    }
    press_owner_ = target.domain.hit_test(word.pos);
    if (press_owner_ == nullptr) {
        press_id_ = 0;
        has_last_click_ = false;
        return;
    }
    press_owner_->captured_ = true;
    press_id_ = press_owner_->id();
    press_button_ = word.button;
    press_modifiers_ = word.modifiers;
    if (word.button != host::kPointerPrimary) {
        has_last_click_ = false;
        if (word.button == host::kPointerSecondary && !target.modal() &&
            context_handler_ != nullptr) {
            context_handler_(*press_owner_, word, context_);
        } else {
            press_owner_->on_aux_pointer_down(word);
        }
        return;
    }
    if (press_owner_->focusable()) {
        if (Widget* previous = target.domain.focused_widget();
            previous != nullptr && previous != press_owner_) {
            previous->set_focused(false);
        }
        press_owner_->set_focused(true);
    }
    press_owner_->on_pointer_down(word.pos, word.modifiers);
}

void InputRouter::deliver(const Delivery& target, const host::PointerUp& word) noexcept {
    if (press_owner_ == nullptr) {
        has_last_click_ = false;
        return;
    }
    if (word.button != press_button_) {
        return;
    }
    auto* owner = std::exchange(press_owner_, nullptr);
    const auto owner_id = std::exchange(press_id_, 0U);
    owner->captured_ = false;
    if (word.button != host::kPointerPrimary) {
        has_last_click_ = false;
        owner->on_aux_pointer_up(word);
        return;
    }
    // Decide where the press landed before a callback moves or removes it.
    const bool inside = owner->bounds().contains(word.pos);
    const auto modifiers = press_modifiers_;
    owner->on_pointer_up(word.pos);
    if (!inside || !target.clock_available) {
        has_last_click_ = false;
        return;
    }
    // Unsigned subtraction keeps the time window valid across clock wrap.
    if (has_last_click_ && last_click_id_ == owner_id &&
        target.now_ms - last_click_ms_ <= kDoubleClickWindowMs &&
        within_click_slop(last_click_pos_, word.pos)) {
        has_last_click_ = false;
        if (auto* live = target.root.input_domain().find_visible(owner_id)) {
            live->on_double_click(word.pos, modifiers);
        }
        return;
    }
    last_click_id_ = owner_id;
    last_click_pos_ = word.pos;
    last_click_ms_ = target.now_ms;
    has_last_click_ = true;
}

void InputRouter::deliver(const Delivery& target, const host::PointerMove& word) const noexcept {
    Widget* receiver = press_owner_ != nullptr ? press_owner_ : target.domain.hit_test(word.pos);
    if (receiver != nullptr) {
        receiver->on_pointer_move(word.pos);
    }
}

void InputRouter::deliver(const Delivery& target, const host::PointerWheel& word) noexcept {
    // The wheel follows hover even during a drag and never takes capture.
    if (Widget* receiver = target.domain.hit_test(word.pos)) {
        receiver->on_pointer_wheel(word);
    }
}

void InputRouter::deliver(const Delivery& target, const host::KeyDown& word) noexcept {
    if (word.code == host::kKeyTab) {
        static_cast<void>(target.domain.advance_focus(target.modal() ? nullptr : focus_scope_));
        return;
    }
    auto* holder = target.domain.focused_widget();
    // A held key must not confirm or dismiss the next dialog. Even a press
    // without a focus holder lasts until its corresponding physical release.
    if (word.code == host::kKeyEnter) {
        if (std::exchange(enter_held_, true)) {
            return;
        }
        enter_owner_ = holder != nullptr ? holder->id() : 0;
    } else if (word.code == host::kKeyEscape) {
        if (std::exchange(escape_held_, true)) {
            return;
        }
        escape_owner_ = holder != nullptr ? holder->id() : 0;
    }
    if (holder != nullptr) {
        holder->on_key_down(word.code, word.modifiers);
    }
}

void InputRouter::deliver(const Delivery& target, const host::KeyUp& word) noexcept {
    auto* holder = target.domain.focused_widget();
    if (word.code == host::kKeyEnter && std::exchange(enter_held_, false) &&
        (holder == nullptr || holder->id() != enter_owner_)) {
        return;
    }
    if (word.code == host::kKeyEscape && std::exchange(escape_held_, false) &&
        (holder == nullptr || holder->id() != escape_owner_)) {
        return;
    }
    if (holder != nullptr) {
        holder->on_key_up(word.code, word.modifiers);
    }
}

void dispatch_event(Widget& root, InputRouter& input, const host::Event& event,
                    std::uint64_t now_ms, bool clock_available) noexcept {
    const InputRouter::Delivery target{
        .root = root,
        .domain = root.input_domain(),
        .now_ms = now_ms,
        .clock_available = clock_available,
    };
    input.sync_capture(target.domain);
    std::visit([&](const auto& word) { input.deliver(target, word); }, event);
    // Press and keyboard callbacks can dismiss their own popup or open another.
    if (input.press_id_ != 0 && !std::holds_alternative<host::PointerMove>(event)) {
        input.sync_capture(root.input_domain());
    }
}

} // namespace visor::ui
