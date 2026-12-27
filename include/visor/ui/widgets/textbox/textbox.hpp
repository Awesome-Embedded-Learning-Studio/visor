/**
 * @file textbox.hpp
 * @brief The single-line editor: a fixed ASCII buffer behind a sliding view
 * window with a focus-gated caret.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/canvas/color.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {

/**
 * The single-line editor's capacity in bytes. Neither ordinary editing nor
 * rollback in path mode requires dynamic storage.
 */
inline constexpr std::size_t kTextBoxCapacity = 64;

/**
 * @brief A single-line text editor, the keyboard's first writing control.
 *
 * Text arrives as the KeyDown convention events.hpp states: a host that
 * produces text maps printable keys to their code points, so printable ASCII
 * (0x20 through 0x7E) lands as characters. The editing semantics ride the
 * core's named codes: Backspace deletes before the caret, Left and Right
 * move it and Enter submits once per press. In path mode Escape restores
 * the most recent set_text or submission, without submitting again.
 *
 * The buffer is ASCII-bytes for now: one char, one byte, one glyph advance.
 * Wide input (CJK through a text-input convention) is a later layer on the
 * same storage, not this one's business.
 *
 * Drawing is a window over the text: the box shows a run of the buffer with
 * the caret always inside its own width, the run sliding forward when the
 * caret would pass the right edge and back when deletion pulls it left of
 * the window. The caret is a scaled ink column after the visible prefix,
 * painted only while the box holds the focus -- an unfocused editor states
 * its text and takes no input.
 *
 * Feedback is the Button shape: plain functions plus context words, on_change
 * per edit and on_submit per Enter.
 */
class TextBox : public Widget {
  public:
    /**
     * @brief What an edit (or an Enter) calls. context is the word handed
     * to the setter, given back untouched.
     */
    using TextHandler = void (*)(TextBox& self, void* context);

    /** @brief Caller-owned checkpoint for one path editor. */
    using PathBuffer = std::array<char, kTextBoxCapacity>;

    /** @brief Bounds the editor and keeps the font and role it draws with. */
    TextBox(base::RectI bounds, const draw::MonoFont& font,
            canvas::ColorRole role = canvas::ColorRole::Foreground) noexcept;

    /**
     * @brief Enables path editing with an initially empty rollback checkpoint.
     * The editor borrows the buffer exclusively for its lifetime. Text changes
     * caused by Escape use the same on_change notification as normal edits.
     */
    TextBox(base::RectI bounds, const draw::MonoFont& font, PathBuffer& checkpoint,
            canvas::ColorRole role = canvas::ColorRole::Foreground) noexcept;

    /** The text so far, as a view over the fixed buffer. */
    [[nodiscard]] std::string_view text() const noexcept;

    /**
     * @brief Replaces the text and establishes the checkpoint in path mode.
     * A change moves the caret to the end and fires on_change. Even unchanged
     * text can become the new checkpoint without firing a notification.
     * @return True if the full value fits. Ordinary editors keep the prefix on
     * overflow. Path editors reject the whole replacement and keep both values.
     */
    bool set_text(std::string_view text) noexcept;

    /**
     * @return True after typing past the path buffer. Enter cannot submit the
     * incomplete path until a deletion, Escape or a successful set_text.
     */
    [[nodiscard]] bool overflowed() const noexcept { return overflowed_; }

    /** @brief Scales the bitmap text, padding and caret by an integer from 1 to 255. */
    void set_scale(int scale) noexcept;

    /** @brief Wires the per-edit feedback and its context word. */
    void set_on_change(TextHandler handler, void* context = nullptr) noexcept;
    /** @brief Wires the Enter feedback and its context word. */
    void set_on_submit(TextHandler handler, void* context = nullptr) noexcept;

    /** An editor takes the keyboard: focus traversal may land here. */
    [[nodiscard]] bool focusable() const noexcept override { return true; }

    /**
     * @brief Applies one key: printables insert, Backspace deletes, arrows move
     * the caret, Enter submits.
     */
    void on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept override;
    /** @brief Rearms submission on release of Enter, not on other key releases. */
    void on_key_up(std::uint32_t code, host::Modifiers modifiers) noexcept override;

  protected:
    /** @brief A release sent to the next focus holder cannot leave Enter latched. */
    void on_focus_lost() noexcept override { enter_held_ = false; }
    /** @brief Recomputes the visible prefix after the editor changes width. */
    void on_bounds_changed() noexcept override { fit_window(); }
    /** @brief Paints the text window and, while focused, the caret column. */
    void on_draw(const Painter& painter) const noexcept override;

  private:
    static constexpr int kPadding = 3;

    /** The caret column's width in pixels. */
    static constexpr int kCaretWidth = 1;

    /** The pixel width of chars_[from, caret_) in the font. */
    [[nodiscard]] int caret_offset(std::size_t from) const noexcept;
    /** Slides the window so the caret sits inside the box's width. */
    void fit_window() noexcept;
    /** Fires the change handler. */
    void changed() noexcept;
    /** Saves the current value before a notification can replace it. */
    void save_checkpoint() noexcept;

    // Every index includes the one-past position. Keeping them byte-sized pays
    // for the optional pointer without adding a second buffer to ordinary boxes.
    static_assert(kTextBoxCapacity <= std::numeric_limits<std::uint8_t>::max());
    std::array<char, kTextBoxCapacity> chars_{};
    std::uint8_t length_ = 0;
    std::uint8_t caret_ = 0;
    std::uint8_t first_visible_ = 0;
    std::uint8_t checkpoint_length_ = 0;
    std::uint8_t scale_ = 1;
    bool enter_held_ = false;
    bool overflowed_ = false;
    canvas::ColorRole role_;
    const draw::MonoFont* font_;
    PathBuffer* checkpoint_ = nullptr;
    TextHandler on_change_ = nullptr;
    void* change_context_ = nullptr;
    TextHandler on_submit_ = nullptr;
    void* submit_context_ = nullptr;
};

} // namespace visor::ui
