/**
 * @file confirm_dialog.hpp
 * @brief A centered, modal question with two explicit answers.
 */

#pragma once

#include <cstdint>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

class PopupLayer;

/**
 * @brief A single keyboard target with two non-overlapping button faces.
 *
 * The layer and font outlive the dialog. Text is borrowed until close. An outside
 * press has no effect. A result is sent after detaching the dialog and restoring
 * focus. Closing the layer directly tears down the dialog without answering it.
 */
class ConfirmDialog final : public Widget {
  public:
    /** @brief Receives true for confirmation and false for cancellation, including Escape. */
    using ResultHandler = void (*)(ConfirmDialog& self, bool confirmed, void* context);

    /** @brief Binds a root-mounted layer and a bitmap font. */
    ConfirmDialog(PopupLayer& layer, const draw::MonoFont& font) noexcept;

    /**
     * @brief Centers the question and selects the left, affirmative button.
     * @return False when the layer is unavailable or cannot fit two hit targets.
     */
    [[nodiscard]] bool open(std::string_view message, int scale = 1,
                            std::string_view confirm = "OK",
                            std::string_view cancel = "Cancel") noexcept;
    /** @return True while the layer holds this dialog. */
    [[nodiscard]] bool is_open() const noexcept;
    /** @brief Repositions the open dialog after a screen or scale change. */
    void relayout(int scale) noexcept;
    /** @return The affirmative button's canvas rectangle, empty when closed. */
    [[nodiscard]] base::RectI confirm_bounds() const noexcept;
    /** @return The negative button's canvas rectangle, empty when closed. */
    [[nodiscard]] base::RectI cancel_bounds() const noexcept;
    /** @brief Sets the result callback and its borrowed context. */
    void set_on_result(ResultHandler handler, void* context = nullptr) noexcept;

    /** @return True so the dialog can receive keyboard answers. */
    [[nodiscard]] bool focusable() const noexcept override { return true; }
    /** @brief Selects and arms the button under a primary press. */
    void on_pointer_down(base::PointI at, host::Modifiers modifiers) noexcept override;
    /** @brief Answers only when the release lands on the original button. */
    void on_pointer_up(base::PointI at) noexcept override;
    /** @brief Clears an interrupted press without answering. */
    void on_pointer_cancel() noexcept override;
    /** @brief Left and Right select, Enter answers and Escape cancels. */
    void on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept override;

  protected:
    /** @brief Paints the question and the two button faces inside their own clips. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    enum class Choice : std::uint8_t { Idle, Confirm, Cancel };

    /** @return The choice at a canvas point, or Idle in the surrounding space. */
    [[nodiscard]] Choice choice_at(base::PointI at) const noexcept;
    /** @brief Detaches the dialog before notifying the caller. */
    void answer(Choice choice) noexcept;
    /** @brief Paints one button and its clipped caption. */
    void draw_button(const Painter& painter, Choice choice) const noexcept;

    PopupLayer& layer_;
    const draw::MonoFont& font_;
    std::string_view message_;
    std::string_view confirm_;
    std::string_view cancel_;
    int scale_ = 1;
    base::RectI message_box_{};
    base::RectI confirm_box_{};
    base::RectI cancel_box_{};
    Choice selected_ = Choice::Confirm;
    Choice pressed_ = Choice::Idle;
    ResultHandler on_result_ = nullptr;
    void* context_ = nullptr;
};

} // namespace visor::ui
