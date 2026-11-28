/**
 * @file point.hpp
 * @brief Two-dimensional point vocabulary with coordinate arithmetic.
 */

#pragma once

#include <concepts>

#include "visor/base/concepts/arithmetic.hpp"

namespace visor::base {

/**
 * @brief A position in 2D space with coordinate-wise arithmetic.
 *
 * @tparam T must be Arithmetic
 */
template <Arithmetic T>
struct Point {
    T x{};
    T y{};

    /** @brief Default point at the origin: both coordinates zero. */
    Point() = default;
    /** @brief Builds a point from two coordinates. */
    constexpr Point(T x, T y) : x(x), y(y) {}

    /** @brief Explicit conversion from a differently typed point, coordinate by coordinate. */
    template <Arithmetic U>
        requires(!std::same_as<U, T>)
    constexpr explicit Point(const Point<U>& other)
        : x(static_cast<T>(other.x)), y(static_cast<T>(other.y)) {}

    /** @brief Equal when both coordinates match. */
    constexpr bool operator==(const Point&) const = default;

    /**
     * @brief Adds the right-hand point coordinate by coordinate.
     * @return *this, so assignments can chain.
     */
    constexpr Point& operator+=(const Point& rhs) {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }

    /**
     * @brief Subtracts the right-hand point coordinate by coordinate.
     * @return *this, so assignments can chain.
     */
    constexpr Point& operator-=(const Point& rhs) {
        x -= rhs.x;
        y -= rhs.y;
        return *this;
    }

    /**
     * @brief Scales both coordinates by the factor.
     * @return *this, so assignments can chain.
     */
    constexpr Point& operator*=(T scale) {
        x *= scale;
        y *= scale;
        return *this;
    }

    /**
     * @brief Divides both coordinates by the divisor.
     * @return *this, so assignments can chain.
     */
    constexpr Point& operator/=(T scale) {
        x /= scale;
        y /= scale;
        return *this;
    }

    /**
     * @brief Dot product with the right-hand point.
     * @return The sum of the coordinate products, as a T.
     */
    [[nodiscard]] constexpr T dot(const Point& rhs) const { return (x * rhs.x) + (y * rhs.y); }
};

/**
 * @brief Component-wise sum of two points.
 * @return A new point; the operands are unchanged.
 */
template <Arithmetic T>
constexpr Point<T> operator+(const Point<T>& a, const Point<T>& b) {
    return Point<T>(a) += b;
}

/**
 * @brief Component-wise difference of two points.
 * @return A new point; the operands are unchanged.
 */
template <Arithmetic T>
constexpr Point<T> operator-(const Point<T>& a, const Point<T>& b) {
    return Point<T>(a) -= b;
}

/**
 * @brief Negates both coordinates.
 * @return A new point; the operand is unchanged.
 */
template <Arithmetic T>
constexpr Point<T> operator-(const Point<T>& p) {
    return Point<T>{-p.x, -p.y};
}

/**
 * @brief Multiplies both coordinates by the scale.
 * @return A new point; the operands are unchanged.
 */
template <Arithmetic T>
constexpr Point<T> operator*(const Point<T>& p, T scale) {
    return Point<T>(p) *= scale;
}

/**
 * @brief Scalar-first spelling of point times scale.
 * @return The same point p * scale yields.
 */
template <Arithmetic T>
constexpr Point<T> operator*(T scale, const Point<T>& p) {
    return p * scale;
}

/**
 * @brief Divides both coordinates by the divisor.
 * @return A new point; the operands are unchanged.
 */
template <Arithmetic T>
constexpr Point<T> operator/(const Point<T>& p, T scale) {
    return Point<T>(p) /= scale;
}

/** @brief Point over integer coordinates. */
using PointI = Point<int>;
/** @brief Point over float coordinates. */
using PointF = Point<float>;
/** @brief Point over double coordinates. */
using PointD = Point<double>;

} // namespace visor::base
