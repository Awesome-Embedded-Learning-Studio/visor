/**
 * @file slider.hpp
 * @brief The horizontal value control: drag the outlined handle along the
 * track.
 */

#pragma once

#include <cstdint>

#include "visor/base/geometry/point.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/**
 * @brief A horizontal value control: drag the handle along the track.
 *
 * The first control built on the gesture foundation: the press grabs (the
 * value jumps to the press position, capture then routes every move to the
 * slider however far it wanders), the moves drag, the release lets go. The
 * value is the handle's left edge offset, 0 through max(), max being the
 * track width minus the handle -- the handle never leaves the track.
 *
 * Left and Right step the value while the slider holds keyboard focus.
 *
 * Value feedback is a plain function plus a context word, the Button shape:
 * no closure, no std::function, the vocabulary stays plain pointers.
 */
class Slider : public Widget {
  public:
    /**
     * @brief What a value change calls. context is the word handed to
     * set_on_value, given back untouched.
     */
    using ValueHandler = void (*)(Slider& self, void* context);

    /** @brief Bounds the track the handle slides in. */
    explicit Slider(base::RectI bounds) noexcept;

    /** The current value: the handle's left edge, 0 through max(). */
    [[nodiscard]] int value() const noexcept;
    /**
     * The largest value: the track width minus the handle. The handle is
     * kHandleWidth wide, so at max() it still ends inside the track.
     */
    [[nodiscard]] int max() const noexcept;

    /**
     * @brief Sets the value, clamped to the track. A changed value reports the
     * bounds as owed repaint and calls the handler; an unchanged one
     * reports and calls nothing, matching the no-op stances elsewhere.
     */
    void set_value(int value) noexcept;

    /**
     * @brief Wires the value feedback. A slider with no handler (or a null one)
     * still tracks and paints its value; changes fire into the quiet.
     */
    void set_on_value(ValueHandler handler, void* context = nullptr) noexcept;

    /**
     * @brief A slider takes the keyboard: Left and Right step the value.
     * @return Always true.
     */
    [[nodiscard]] bool focusable() const noexcept override { return true; }
    /** @brief Steps the value by one for Left and Right. */
    void on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept override;

    /** @brief Grabs the handle: the value jumps to the press position. */
    void on_pointer_down(base::PointI at, host::Modifiers modifiers) noexcept override;
    /** @brief Drags the handle to the move's position while the grab holds. */
    void on_pointer_move(base::PointI at) noexcept override;
    /** @brief Lets go of the grab; the value stays where the drag left it. */
    void on_pointer_up([[maybe_unused]] base::PointI at) noexcept override;
    /** @brief Releases an interrupted pointer grab. */
    void on_pointer_cancel() noexcept override { dragging_ = false; }

  protected:
    /** @brief Paints the track line and the outlined handle at the value. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    /** The outlined thumb remains visible on either theme polarity. */
    static constexpr int kHandleWidth = 7;

    /** Maps a pointer x to the value it names, clamped to the track. */
    [[nodiscard]] int value_at(int x) const noexcept;

    bool dragging_ = false;
    int value_ = 0;
    ValueHandler on_value_ = nullptr;
    void* value_context_ = nullptr;
};

} // namespace visor::ui
