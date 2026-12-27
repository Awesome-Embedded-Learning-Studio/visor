/**
 * @file angle.hpp
 * @brief Fixed-point directions for integer dial and arc geometry.
 */
#pragma once

namespace visor::base {

/** @brief One whole unit of fixed-point sine. */
inline constexpr int kSineScale = 4096;

/**
 * @brief Approximates sine with Bhaskara's rational formula in degrees.
 * @return Signed sine in units of 1/4096, periodic for negative angles too.
 */
[[nodiscard]] constexpr int sine_degrees(int degrees) noexcept {
    int d = degrees % 360;
    if (d < 0) {
        d += 360;
    }
    const int sign = d >= 180 ? -1 : 1;
    d %= 180;
    const int product = d * (180 - d);
    return sign * ((4 * product * kSineScale) / (40500 - product));
}

} // namespace visor::base
