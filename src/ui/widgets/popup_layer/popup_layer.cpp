#include "visor/ui/widgets/popup_layer/popup_layer.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

PopupLayer::PopupLayer(base::RectI bounds) noexcept : Widget{bounds} {
    set_visible(false);
}

bool PopupLayer::open(Widget* content) noexcept {
    if (content == nullptr || content == this || content_ != nullptr ||
        (parent_ != nullptr && &parent_->input_domain() != parent_)) {
        return false;
    }
    if (!add_child(content)) {
        return false;
    }
    content_ = content;
    set_visible(true);
    static_cast<void>(raise());
    return true;
}

bool PopupLayer::open_modal(Widget* content, bool dismiss_outside) noexcept {
    if (parent_ == nullptr || parent_->parent_ != nullptr || content == nullptr ||
        !content->visible() || !open(content)) {
        return false;
    }
    modal_ = true;
    dismiss_outside_ = dismiss_outside;
    release_input_in(*content);
    if (const auto* previous = parent_->focused_widget()) {
        return_focus_ = previous->id();
    }
    // Do not wait for the next event. The same popup may close and reopen
    // between the two edges of a press, without any change in widget IDs.
    release_input_in(*parent_);
    static_cast<void>(advance_focus());
    return true;
}

Widget* PopupLayer::close() noexcept {
    if (content_ == nullptr) {
        return nullptr;
    }
    Widget* content = content_;
    if (!remove_child(content)) {
        return nullptr; // the layer stays open if the child cannot detach
    }
    content_ = nullptr;
    modal_ = false;
    dismiss_outside_ = true;
    set_visible(false);
    if (return_focus_ != 0 && parent_ != nullptr) {
        auto* previous = parent_->find_visible(return_focus_);
        if (previous != nullptr && previous->focusable() && parent_->focused_widget() == nullptr) {
            previous->set_focused(true);
        }
    }
    return_focus_ = 0;
    return content;
}

void PopupLayer::set_on_dismiss(DismissHandler handler, void* context) noexcept {
    on_dismiss_ = handler;
    dismiss_context_ = context;
}

void PopupLayer::on_aux_pointer_down(const host::PointerDown& event) noexcept {
    on_pointer_down(event.pos, event.modifiers);
}

void PopupLayer::on_pointer_down([[maybe_unused]] base::PointI at,
                                 [[maybe_unused]] host::Modifiers modifiers) noexcept {
    if (content_ == nullptr || !dismiss_outside_) {
        return;
    }
    Widget* content = close();
    if (on_dismiss_ != nullptr) {
        on_dismiss_(*this, *content, dismiss_context_);
    }
}

} // namespace visor::ui
