/**
 * @file shapes.hpp
 * @brief Integer shape rasterization through Painter, with no retained storage.
 *
 * Coordinates are in scene pixels. Non-positive widths, negative radii and empty
 * boxes draw nothing. Shapes use whole-scene geometry even for strip replays.
 * Without a painter window, a walk longer than 65,536 samples is rejected.
 */
#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/style/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>

namespace visor::ui {

/** @brief Maximum row count or segment length in pixels with no known window. */
inline constexpr int kMaxUnclippedSteps = 65536;

/** @brief An unresolved theme role or a literal ink, as accepted by Painter. */
using ShapeColor = std::variant<canvas::ColorRole, canvas::Ink>;

/** @brief Pattern along the major axis. Dashes and dot spacing scale with the width. */
enum class LineStyle : std::uint8_t { Solid, Dashed, Dotted };

/**
 * @brief A square brush from 1 to 255 pixels, biased right and down at even widths.
 * Dashes cover three widths then skip two. Dots are spaced two widths apart.
 */
struct Stroke {
    int width = 1;
    LineStyle style = LineStyle::Solid;
};

/** @brief Draws an inclusive line, or one brush mark at coincident endpoints. */
void draw_line(const Painter& painter, base::PointI from, base::PointI to, ShapeColor color,
               Stroke stroke = {}) noexcept;

/** @brief Draws an open path with a continuous pattern, including across clipped joins. */
void draw_polyline(const Painter& painter, std::span<const base::PointI> points, ShapeColor color,
                   Stroke stroke = {}) noexcept;

/** @brief Draws only the inner border of a half-open box, preserving its interior. */
void draw_rect(const Painter& painter, base::RectI area, ShapeColor color, int width = 1) noexcept;

/** @brief Draws an inner border using the corner geometry of Painter::fill_rounded. */
void draw_rounded_rect(const Painter& painter, base::RectI area, ShapeColor color,
                       const CornerRadius& corners, int width = 1) noexcept;

/** @brief Draws an inward circular outline. Radius zero paints one pixel. */
void draw_circle(const Painter& painter, base::PointI center, int radius, ShapeColor color,
                 int width = 1) noexcept;

/** @brief Fills a disc centred on a pixel, including the four axial extremes. */
void fill_circle(const Painter& painter, base::PointI center, int radius,
                 ShapeColor color) noexcept;

/** @brief Draws an inward outline of the ellipse inscribed in a half-open box. */
void draw_ellipse(const Painter& painter, base::RectI area, ShapeColor color,
                  int width = 1) noexcept;

/** @brief Fills the ellipse inscribed in a half-open box, sampling pixel centres. */
void fill_ellipse(const Painter& painter, base::RectI area, ShapeColor color) noexcept;

/**
 * @brief Draws a circular arc without spokes. Zero degrees points right, positive
 * sweeps turn clockwise. Both rays are included. Zero sweep is empty and a
 * magnitude of at least 360 makes a complete circle.
 */
void draw_arc(const Painter& painter, base::PointI center, int radius, int start_degrees,
              int sweep_degrees, ShapeColor color, int width = 1) noexcept;

/** @brief Fills a circular sector using the signed sweep convention of draw_arc. */
void fill_sector(const Painter& painter, base::PointI center, int radius, int start_degrees,
                 int sweep_degrees, ShapeColor color) noexcept;

/** @brief Draws the three sides as one closed path. */
void draw_triangle(const Painter& painter, base::PointI a, base::PointI b, base::PointI c,
                   ShapeColor color, Stroke stroke = {}) noexcept;

/** @brief Fills a triangle with the same half-open edge rule as fill_polygon. */
void fill_triangle(const Painter& painter, base::PointI a, base::PointI b, base::PointI c,
                   ShapeColor color) noexcept;

/** @brief Draws a closed path. One vertex draws a point, two draw a single segment. */
void draw_polygon(const Painter& painter, std::span<const base::PointI> points, ShapeColor color,
                  Stroke stroke = {}) noexcept;

/** @brief Maximum number of intersections stored on the stack per filled polygon row. */
inline constexpr std::size_t kMaxPolygonVertices = 64;

/**
 * @brief Fills even-odd spans at integer coordinates. Top and left edges belong
 * to the fill, bottom and right edges do not. Fewer than three or more than
 * kMaxPolygonVertices vertices draw nothing. The first point need not be repeated.
 */
void fill_polygon(const Painter& painter, std::span<const base::PointI> points,
                  ShapeColor color) noexcept;

} // namespace visor::ui
