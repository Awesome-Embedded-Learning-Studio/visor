/**
 * @file size.hpp
 * @brief Width-and-height extent vocabulary for two-dimensional geometry.
 */

#pragma once
#include "visor/base/concepts/arithmetic.hpp"

namespace visor::base {
/**
 * @brief A two-dimensional extent measured as width and height.
 */
template <Arithmetic T>
struct Size {
    T w{};
    T h{};
    /** @brief Equal when width and height match. */
    constexpr bool operator==(const Size&) const = default;
};

/** @brief Extent with integer width and height. */
using SizeI = Size<int>;

} // namespace visor::base
