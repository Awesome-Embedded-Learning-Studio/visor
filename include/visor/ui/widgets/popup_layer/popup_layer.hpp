/**
 * @file popup_layer.hpp
 * @brief A full-screen transparent mount that floats one subtree above the
 * window that logically owns it.
 */

#pragma once

#include <cstdint>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/**
 * @brief A full-screen transparent mount for one floating subtree.
 *
 * The layer is added to the tree's root and starts hidden. open() adopts the
 * content as its only child, raises the layer above its siblings, and shows
 * it. The content positions itself in absolute canvas coordinates, so it is
 * not constrained by the geometry of the window that logically owns it; that
 * window is not its parent. Mounting on the root is what makes a menu able
 * to hang past the window edge.
 *
 * Because the layer covers the screen, hit testing outside the content stops
 * at the layer itself. Its on_pointer_down closes the popup and consumes the
 * press, so the widget underneath never hears it. Moves and wheels outside
 * the content stop at the layer too, which keeps hover and scroll behind a
 * popup quiet; inside the content, ordinary delivery applies.
 *
 * close() detaches the content and returns it, or null when nothing was
 * open. The caller keeps ownership: the layer never destroys the content.
 * The dismiss callback fires only when an outside press closed the popup,
 * not for an explicit close.
 *
 * Opening and closing toggle the layer's visibility, and the layer's bounds
 * are the whole screen, so each toggle reports the screen as owing repaint.
 * That is the first version's price: correct and never under-covering, at one
 * full-screen rebuild per open or close. A later cut can swap the toggle for
 * an input guard that reports only the content box.
 *
 * The layer itself is not focusable. A popup that must never take keyboard
 * focus should build its content from non-focusable widgets; a focusable
 * child still becomes the focus holder through the ordinary press path.
 */
class PopupLayer final : public Widget {
  public:
    /**
     * Called after an outside press detached the content. The content is
     * still alive and caller-owned at the call.
     */
    using DismissHandler = void (*)(PopupLayer& self, Widget& content, void* context);

    /** @brief Bounds the layer to the screen it covers. */
    explicit PopupLayer(base::RectI bounds) noexcept;

    /**
     * Adopts content and shows the layer. False when content is null, this
     * layer, already open, or already owned by another parent. The layer
     * raises itself, so it paints and hits above the root's other children.
     */
    [[nodiscard]] bool open(Widget* content) noexcept;

    /**
     * @brief Opens a root-mounted popup that owns keyboard and pointer input until close().
     * The first focusable descendant receives focus. A close restores the previous
     * holder only if it is still present and visible. A second modal must wait.
     * @param[in] content Borrowed subtree. Detach it with close() before destruction.
     * @param[in] dismiss_outside Outside presses dismiss menus but not confirmation dialogs.
     * @return False for an invalid mount or content, or if a modal is already active.
     */
    [[nodiscard]] bool open_modal(Widget* content, bool dismiss_outside = true) noexcept;

    /** Detaches and returns the content, or null when nothing was open. */
    [[nodiscard]] Widget* close() noexcept;

    /**
     * @brief Whether the layer currently holds content.
     * @return True while a popup is open.
     */
    [[nodiscard]] bool is_open() const noexcept { return content_ != nullptr; }
    /**
     * @brief The mounted subtree, if any.
     * @return The content the layer adopted, null while closed.
     */
    [[nodiscard]] Widget* content() const noexcept { return content_; }

    /** @brief Wires the dismiss callback and its context word. */
    void set_on_dismiss(DismissHandler handler, void* context = nullptr) noexcept;

    /**
     * @brief An outside press lands on the layer itself (the content and its
     * children were asked first), so this closes and consumes it.
     */
    void on_pointer_down(base::PointI at, host::Modifiers modifiers) noexcept override;
    /** @brief An auxiliary press on the backdrop has the same dismissal policy. */
    void on_aux_pointer_down(const host::PointerDown& event) noexcept override;

  protected:
    /** @brief Paints nothing; the content child carries every pixel. */
    void on_draw([[maybe_unused]] const Painter& painter) const noexcept override {}
    // The layer paints nothing; the content child carries every pixel.

  private:
    Widget* content_ = nullptr;
    std::uint32_t return_focus_ = 0;
    bool dismiss_outside_ = true;
    DismissHandler on_dismiss_ = nullptr;
    void* dismiss_context_ = nullptr;
};

} // namespace visor::ui
