/**
 * @file host_clock.hpp
 * @brief The steady-clock helper the window hosts' clock thunks share. Private
 * to src/bindings: nothing here is part of the public API.
 */

#pragma once

#include <chrono>
#include <cstdint>

namespace visor::host::detail {

/**
 * @brief Milliseconds elapsed on the steady clock between the given epoch and
 * now, read by unsigned subtraction.
 * @return The elapsed whole milliseconds.
 */
[[nodiscard]] inline std::uint64_t
steady_millis_since(std::chrono::steady_clock::time_point epoch) noexcept {
    const auto now = std::chrono::steady_clock::now();
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now - epoch).count());
}

} // namespace visor::host::detail
