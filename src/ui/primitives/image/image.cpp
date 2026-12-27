#include "visor/ui/primitives/image/image.hpp"

#include <algorithm>
#include <cstdint>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/draw/pixel_source.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/widget.hpp"

namespace visor::ui {
namespace {

[[nodiscard]] base::PointI centered(base::SizeI box, base::SizeI content) noexcept {
    return {(box.w - content.w) / 2, (box.h - content.h) / 2};
}

// One source-to-destination ratio per axis. Cover uses the same ratio for
// both axes so even a fractional crop stays centered. Contain first rounds
// its letterboxed extent to whole pixels, then maps each axis end to end.
struct Ratio {
    std::int64_t from;
    std::int64_t to;
};

// The first sample is at the center of a destination pixel. Carry the
// remainder between samples to avoid a division per pixel and cumulative
// rounding errors. The initial phase includes any strip or crop offset.
class Sampler {
  public:
    Sampler(int source, int target, int offset, Ratio ratio) noexcept
        : denominator_(2 * ratio.to), whole_(ratio.from / ratio.to),
          fraction_(2 * (ratio.from % ratio.to)) {
        const auto crop = (source * ratio.to) - (target * ratio.from);
        const auto first = crop + (((2LL * offset) + 1) * ratio.from);
        index_ = first / denominator_;
        remainder_ = first % denominator_;
    }

    [[nodiscard]] int next() noexcept {
        const int result = static_cast<int>(index_);
        index_ += whole_;
        remainder_ += fraction_;
        if (remainder_ >= denominator_) {
            ++index_;
            remainder_ -= denominator_;
        }
        return result;
    }

  private:
    std::int64_t denominator_;
    std::int64_t whole_;
    std::int64_t fraction_;
    std::int64_t index_;
    std::int64_t remainder_;
};

void paint_scaled(const Painter& painter, const draw::PixelSource& source, base::RectI box,
                  base::RectI clip, bool cover) noexcept {
    const auto size = source.size();
    base::RectI target{.size = box.size};
    Ratio x{.from = size.w, .to = box.size.w};
    Ratio y{.from = size.h, .to = box.size.h};
    const bool wider = x.from * y.to > y.from * x.to;
    auto& major = wider ? x : y;
    auto& minor = wider ? y : x;
    if (cover) {
        major = minor;
    } else {
        const auto extent = (minor.from * major.to) / major.from;
        minor.to = std::max<std::int64_t>(1, extent);
        target.size = {.w = static_cast<int>(x.to), .h = static_cast<int>(y.to)};
        target.pos = centered(box.size, target.size);
    }
    const auto visible = base::intersect(target, clip);
    if (visible.is_empty()) {
        return;
    }
    const auto origin = box.pos + visible.pos;
    const auto offset = visible.pos - target.pos;
    const Sampler first_column{size.w, target.size.w, offset.x, x};
    Sampler rows{size.h, target.size.h, offset.y, y};
    for (int row = 0; row < visible.size.h; ++row) {
        const int source_y = rows.next();
        auto columns = first_column;
        for (int column = 0; column < visible.size.w; ++column) {
            painter.plot(origin + base::PointI{column, row},
                         source.pixel({columns.next(), source_y}));
        }
    }
}

} // namespace

Image::Image(base::RectI bounds, const draw::PixelSource& source, ImageFit fit) noexcept
    : Widget(bounds), source_(source), fit_(fit) {}

void Image::set_source(const draw::PixelSource& source) noexcept {
    source_ = source;
    invalidate(bounds());
}

void Image::set_fit(ImageFit fit) noexcept {
    if (fit_ != fit) {
        fit_ = fit;
        invalidate(bounds());
    }
}

void Image::on_draw(const Painter& painter) const noexcept {
    const auto box = bounds();
    if (!source_.valid() || box.is_empty()) {
        return;
    }
    const auto clip =
        draw::pixel_region(box.pos, box.size, painter.visible_bounds().value_or(box), 1);
    if (clip.is_empty()) {
        return;
    }
    if (fit_ == ImageFit::Original || fit_ == ImageFit::Center || source_.size() == box.size) {
        const auto offset =
            fit_ == ImageFit::Center ? centered(box.size, source_.size()) : base::PointI{};
        const auto visible = base::intersect({.pos = offset, .size = source_.size()}, clip);
        if (!visible.is_empty()) {
            const base::RectI crop{.pos = visible.pos - offset, .size = visible.size};
            const auto at = box.pos + visible.pos;
            if (crop.size == source_.size()) {
                painter.draw_pixels(at, source_);
            } else {
                painter.draw_pixels(at, source_.subregion(crop));
            }
        }
    } else {
        paint_scaled(painter, source_, box, clip, fit_ == ImageFit::Cover);
    }
}

} // namespace visor::ui
