/**
 * @file key_repeat.hpp
 * @brief Client-side key repetition for the Wayland keyboard, on the
 * caller's monotonic clock.
 */

#pragma once

#include <cstdint>
#include <optional>

namespace visor::host::wayland {

/**
 * Client-side repetition for the raw evdev keyboard. All deadlines use the
 * caller's monotonic microseconds, so tests need neither a seat nor sleeps.
 */
class KeyRepeat {
  public:
    /**
     * @brief Installs the compositor's rate and delay, replacing the
     * conventional defaults.
     * Older keyboards have no repeat_info event; use conventional defaults
     * until the compositor supplies its own rate and delay.
     */
    void configure(std::int32_t rate, std::int32_t delay_ms, std::uint64_t now_us) noexcept;

    /**
     * @brief Feeds one key press or release into the repeat state.
     * A modifier press leaves the current repeat running. A newly pressed
     * repeatable key takes over; releasing it does not resume an older key.
     */
    void key(std::uint32_t code, bool pressed, bool repeatable, std::uint64_t now_us) noexcept;

    /** @brief Stops the current repeat; no word leaves until a new press. */
    void cancel() noexcept { key_.reset(); }

    /**
     * @brief Reads the repeat word due at this poll.
     * Missed intervals collapse into one press, rather than a burst of old
     * input after a slow frame. The next deadline stays on the same cadence.
     * @return The repeating key code when its deadline has passed, otherwise
     * nothing.
     */
    [[nodiscard]] std::optional<std::uint32_t> poll(std::uint64_t now_us) noexcept;

  private:
    std::uint64_t interval_us_ = 40'000;
    std::uint64_t delay_us_ = 600'000;
    std::uint64_t next_us_ = 0;
    std::optional<std::uint32_t> key_;
};

} // namespace visor::host::wayland
