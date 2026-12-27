/**
 * @file input_router.hpp
 * @brief Caller-owned input state beside the tree: press capture, the Tab
 * focus scope, and the event dispatcher that feeds the widgets.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/**
 * @brief The pointer's press ownership, held between events.
 *
 * A press owns the pointer: once a PointerDown lands on a widget (or on
 * nobody), every following PointerMove and the PointerUp belong to that same
 * destination regardless of where they fall, until the release ends the
 * ownership. That is capture, and it is what makes a stranded press
 * impossible (a release outside the pressed control still reaches it) and a
 * drag possible (the owner keeps hearing moves after the pointer leaves its
 * bounds).
 *
 * The router is caller-owned state beside the tree, the same stance
 * DirtyRegions takes: press ownership outlives a round, so no round-local
 * home would do. The single-pointer assumption is the spec's world (one
 * event queue, one consumer); one press session exists at a time, whatever
 * button id carried the down.
 *
 * Tab's focus domain lives here for the same reason. Null (the default) is
 * the root domain, the whole dispatched tree, which keeps the historical Tab
 * behavior. A window that wants Tab to cycle inside itself names its subtree
 * with set_focus_scope; changing the active window is that one call. The
 * pointer is a non-owning hint: advance_focus() compares it against the live
 * tree and falls back to the root domain when it no longer names a member, so
 * a window torn down without clearing the scope degrades safely instead of
 * steering the walk into freed memory. Clearing or replacing the hint when a
 * window closes is still the caller's job, because only the caller knows the
 * window is gone.
 *
 * The first click of a double click lives here too. A click is a primary press
 * and release on the same widget, released inside its bounds. Two such clicks
 * on the same widget, no further apart than kDoubleClickWindowMs and no
 * farther than kDoubleClickSlopPx per axis, make the second release call the
 * widget's on_double_click after its own on_pointer_up. The single click is
 * never delayed: every press/release pair acts immediately, and the double
 * click is an extra gesture. A clock is required for the comparison; with no
 * clock the gesture stays off rather than treating now_ms 0 as a time. A
 * release that is not a qualifying primary click clears the pending first
 * click: a right click, a drag that ends off the widget, or a press that hit
 * nobody. A qualifying click on another widget replaces it, so the sequence
 * starts over on the new widget.
 *
 * The pending click stores the widget's id, not its address, so a widget that
 * leaves the tree cannot be confused with a later one that reuses the same
 * memory. The second press's modifiers are kept for the callback, because the
 * release word carries none.
 */
class InputRouter {
  public:
    /** @brief A secondary press identifies its target without activating or focusing it. */
    using ContextHandler = void (*)(Widget& source, const host::PointerDown& event, void* context);

    /** @brief Installs a scene-wide context menu request handler, suppressed inside a modal. */
    void set_on_context_menu(ContextHandler handler, void* context = nullptr) noexcept {
        context_handler_ = handler;
        context_ = context;
    }

    /** The window two clicks may span and still count as a double click. */
    static constexpr std::uint64_t kDoubleClickWindowMs = 500;

    /** The per-axis slop allowed between the two release positions. */
    static constexpr int kDoubleClickSlopPx = 4;

    /**
     * The capture as of the last dispatch, null when no widget owns the press.
     * Do not retain or dereference this borrowed pointer after changing the tree.
     */
    [[nodiscard]] Widget* press_owner() const noexcept { return press_owner_; }

    /**
     * @brief Names the subtree Tab traversal stays inside. Null restores the
     * root domain. The pointer is not owned and is never dereferenced unless it is
     * still a member of the dispatched tree.
     */
    void set_focus_scope(Widget* scope) noexcept { focus_scope_ = scope; }
    /**
     * @brief The subtree Tab traversal is bounded to, null for the root domain.
     * @return The focus scope pointer last set, exactly as stored.
     */
    [[nodiscard]] Widget* focus_scope() const noexcept { return focus_scope_; }

  private:
    // dispatch_event is the one writer: ownership changes only as events
    // arrive, never by hand.
    friend void dispatch_event(Widget& root, InputRouter& input, const host::Event& event,
                               std::uint64_t now_ms, bool clock_available) noexcept;

    struct Delivery;
    void sync_capture(Widget& domain) noexcept;
    void deliver(const Delivery& target, const host::PointerDown& word) noexcept;
    void deliver(const Delivery& target, const host::PointerUp& word) noexcept;
    void deliver(const Delivery& target, const host::PointerMove& word) const noexcept;
    static void deliver(const Delivery& target, const host::PointerWheel& word) noexcept;
    void deliver(const Delivery& target, const host::KeyDown& word) noexcept;
    void deliver(const Delivery& target, const host::KeyUp& word) noexcept;

    Widget* press_owner_ = nullptr;
    std::uint32_t press_id_ = 0;
    std::uint32_t domain_id_ = 0;
    std::uint32_t enter_owner_ = 0;
    std::uint32_t escape_owner_ = 0;
    bool enter_held_ = false;
    bool escape_held_ = false;
    ContextHandler context_handler_ = nullptr;
    void* context_ = nullptr;
    Widget* focus_scope_ = nullptr;
    // The press in flight carries its button and modifiers so the release
    // can tell a click from a drag and the double-click callback can see what
    // was held at the press.
    std::uint32_t press_button_ = 0;
    host::Modifiers press_modifiers_;
    // The pending first click of a double click, identified by the widget id
    // rather than its address. Zero marks empty; the counter starts at one
    // and has_last_click_ guards the first comparison.
    std::uint32_t last_click_id_ = 0;
    base::PointI last_click_pos_;
    std::uint64_t last_click_ms_ = 0;
    bool has_last_click_ = false;
};

/**
 * @brief Delivers one event to the tree through the router. Declared here,
 * defined in the source: the dispatcher knows every event word, the
 * widgets know none of them.
 *
 * Pointer presses set the router's ownership (hit testing picks the first
 * owner; a press that finds nobody owns nothing); moves go to the owner
 * while a press is held and to hit testing's topmost widget otherwise (the
 * hover foundation); the release goes to the owner wherever it lands and
 * retires the ownership. The wheel is a hover word: it goes to the topmost
 * widget under the pointer and leaves ownership alone. A modal layer replaces
 * the root as the domain for pointer input, keyboard and Tab traversal. Enter
 * and Escape latch until release so a repeat cannot answer another popup.
 * Other key codes go to the focus holder verbatim.
 *
 * now_ms is the round's clock reading, shared by every event the round
 * dispatches. clock_available is the host table's has_clock() answer for the
 * same round: with no clock the double-click comparison stays off, because
 * now_ms 0 is a real time and cannot stand in for "no clock".
 */
void dispatch_event(Widget& root, InputRouter& input, const host::Event& event,
                    std::uint64_t now_ms, bool clock_available) noexcept;

} // namespace visor::ui
