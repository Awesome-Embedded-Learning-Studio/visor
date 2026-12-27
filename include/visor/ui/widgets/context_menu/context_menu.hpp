/**
 * @file context_menu.hpp
 * @brief A modal list of borrowed commands anchored at a canvas point.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

class PopupLayer;

/**
 * @brief A single focus target with one visible window over a command list.
 *
 * The layer and font outlive the menu. Keep the items and their labels stable
 * until close. Activation detaches the menu first, so a handler can open a
 * confirmation on the same layer. Escape and outside presses never activate.
 */
class ContextMenu final : public Widget {
  public:
    /** @brief A borrowed, single-line caption and its availability. */
    struct Item {
        std::string_view label;
        bool enabled = true;
    };

    /** @brief Receives the original item index, independent of scrolling. */
    using ActivateHandler = void (*)(ContextMenu& self, std::size_t index, void* context);

    /** @brief Binds the menu to a root-mounted layer and a bitmap font. */
    ContextMenu(PopupLayer& layer, const draw::MonoFont& font) noexcept;

    /**
     * @brief Opens at the nearest position that fits inside the layer.
     * @return False for an empty list, an unavailable layer or an empty screen.
     */
    [[nodiscard]] bool open(base::PointI anchor, std::span<const Item> items,
                            int scale = 1) noexcept;
    /** @return True while the layer holds this menu. */
    [[nodiscard]] bool is_open() const noexcept;
    /** @brief Repositions an open menu after a screen or scale change. */
    void relayout(int scale) noexcept;
    /** @return The visible row in canvas coordinates, empty for a hidden or absent item. */
    [[nodiscard]] base::RectI item_bounds(std::size_t index) const noexcept;
    /** @return The active item index, or -1 when no item is highlighted. */
    [[nodiscard]] int highlighted() const noexcept { return is_open() ? highlighted_ : -1; }
    /** @brief Sets the action handler and its borrowed context. */
    void set_on_activate(ActivateHandler handler, void* context = nullptr) noexcept;

    /** @return True so the modal layer can focus the menu itself. */
    [[nodiscard]] bool focusable() const noexcept override { return true; }
    /** @brief Arms an enabled command on a primary press. */
    void on_pointer_down(base::PointI at, host::Modifiers modifiers) noexcept override;
    /** @brief Completes a click only on the original row. */
    void on_pointer_up(base::PointI at) noexcept override;
    /** @brief Clears a press when capture is interrupted. */
    void on_pointer_cancel() noexcept override { pressed_ = -1; }
    /** @brief Tracks enabled rows under the pointer. */
    void on_pointer_move(base::PointI at) noexcept override;
    /** @brief Scrolls by whole rows when the menu is taller than the screen. */
    void on_pointer_wheel(const host::PointerWheel& wheel) noexcept override;
    /** @brief Up and Down skip disabled items. Enter activates and Escape dismisses. */
    void on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept override;

  protected:
    /** @brief Paints only visible rows without advancing the selection. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    /** @return The enabled item under the pointer, or -1 outside enabled rows. */
    [[nodiscard]] int enabled_at(base::PointI at) const noexcept;
    /** @brief Reveals a highlighted item without passing either end of the list. */
    void reveal() noexcept;
    /** @brief Advances one enabled row in the requested direction. */
    void step(int direction) noexcept;
    /** @brief Closes the menu before notifying the action handler. */
    void activate(int index) noexcept;

    PopupLayer& layer_;
    const draw::MonoFont& font_;
    std::span<const Item> items_;
    base::PointI anchor_;
    int scale_ = 1;
    int row_height_ = 1;
    int first_ = 0;
    int visible_rows_ = 0;
    int highlighted_ = -1;
    int pressed_ = -1;
    ActivateHandler on_activate_ = nullptr;
    void* context_ = nullptr;
};

} // namespace visor::ui
