#include "cases.hpp"
#include "testing.hpp"

#include "../../examples/ui/desktop_controls/desktop_scene.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace {

namespace host = visor::host;
namespace desktop = visor::demo::desktop;
using desktop::Scene;
using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::Canvas;
using visor::canvas::Mono1Traits;
using visor::canvas::Xrgb8888Traits;
using visor::ui::CanvasPainter;
using visor::ui::dispatch_event;

void key(Scene& scene, std::uint32_t code) {
    dispatch_event(scene, scene.input, host::KeyDown{.code = code}, 0, false);
    dispatch_event(scene, scene.input, host::KeyUp{.code = code}, 0, false);
}

PointI center(RectI area) {
    return area.pos + PointI{area.size.w / 2, area.size.h / 2};
}

// A one-pixel window asks the actual paint walk which control owns an edge.
// No expected color is taken from the input hit test or from a layout formula.
std::uint32_t color_at(const Scene& scene, PointI at) {
    Canvas<{.w = 1, .h = 1}, Xrgb8888Traits> frame;
    const RectI window{.pos = at, .size = {.w = 1, .h = 1}};
    scene.draw(CanvasPainter{frame, window, scene.effective_theme()});
    return frame.get({});
}

void check_edges(Scene& scene) {
    const std::array<visor::ui::Widget*, 7> controls{
        &scene.theme_button, &scene.files, &scene.preview, &scene.reset,
        &scene.path,         &scene.tree,  &scene.list,
    };
    for (std::size_t i = 0; i < controls.size(); ++i) {
        const auto area = controls[i]->bounds();
        VISOR_CHECK(!area.is_empty());
        VISOR_CHECK_EQ(visor::base::intersect(area, scene.bounds()), area);
        for (std::size_t j = i + 1; j < controls.size(); ++j) {
            VISOR_CHECK(visor::base::intersect(area, controls[j]->bounds()).is_empty());
        }
    }
    for (auto* task : {&scene.theme_button, &scene.files, &scene.preview, &scene.reset}) {
        if (auto* focus = scene.focused_widget()) {
            focus->set_focused(false);
        }
        const auto area = task->bounds();
        const auto last = area.pos + PointI{area.size.w - 1, area.size.h - 1};
        const auto& theme = scene.effective_theme();
        const auto edge = task == &scene.files ? theme.accent : theme.border;
        VISOR_CHECK_EQ(color_at(scene, area.pos), edge.argb);
        VISOR_CHECK_EQ(color_at(scene, last), edge.argb);
        for (const auto outside : {
                 area.pos - PointI{1, 0},
                 area.pos - PointI{0, 1},
                 last + PointI{1, 0},
                 last + PointI{0, 1},
             }) {
            VISOR_CHECK_EQ(color_at(scene, outside), theme.background.argb);
            VISOR_CHECK_EQ(scene.hit_test(outside), &scene);
            scene.click(outside);
            VISOR_CHECK(!task->pressed());
        }
        // Release just outside the right edge to leave the current theme and
        // modal state unchanged while checking every button's real capture.
        for (const auto point : {area.pos, last}) {
            dispatch_event(scene, scene.input,
                           host::PointerDown{.button = host::kPointerPrimary, .pos = point}, 0,
                           false);
            VISOR_CHECK_EQ(scene.input.press_owner(), task);
            VISOR_CHECK(task->pressed());
            dispatch_event(
                scene, scene.input,
                host::PointerUp{.button = host::kPointerPrimary, .pos = last + PointI{1, 0}}, 0,
                false);
            VISOR_CHECK(!task->pressed());
        }
    }
    VISOR_CHECK(!scene.dialog.is_open());
}

void check_layout() {
    Scene scene;
    VISOR_CHECK(scene.initialize());
    for (const int scale : {1, 2}) {
        // Change the same tree in place. Odd physical widths also exercise
        // the spare pixel in both the two-pane and three-button layouts.
        for (const auto logical : {SizeI{.w = 320, .h = 208}, SizeI{.w = 487, .h = 297}}) {
            const SizeI size{.w = (logical.w * scale) + 1, .h = logical.h * scale};
            VISOR_CHECK(scene.layout(size, scale));
            VISOR_CHECK_EQ(scene.bounds().size, size);
            VISOR_CHECK_EQ(scene.list.row_height(), desktop::kRowHeight * scale);
            VISOR_CHECK_EQ(scene.tree.row_height(), scene.list.row_height());
            check_edges(scene);
            const auto before = color_at(scene, {});
            scene.click(center(scene.theme_button.bounds()));
            VISOR_CHECK(color_at(scene, {}) != before);
            check_edges(scene);
            scene.list.set_scroll_offset(0);
            const auto start = scene.list.bounds().pos;
            const int pitch = scene.list.row_height();
            scene.click(start + PointI{6 * scale, pitch - 1});
            VISOR_CHECK_EQ(scene.list.selected(), 0);
            scene.click(start + PointI{6 * scale, pitch});
            VISOR_CHECK_EQ(scene.list.selected(), 1);
            const auto mark = start + PointI{scene.list.viewport().size.w - 3, pitch};
            VISOR_CHECK_EQ(color_at(scene, mark), scene.effective_theme().accent.argb);
        }
    }
    const auto before = scene.bounds();
    VISOR_CHECK(!scene.layout({.w = 319, .h = 208}, 1));
    VISOR_CHECK(!scene.layout(desktop::kScreen, 0));
    VISOR_CHECK_EQ(scene.bounds(), before);
}

template <typename Traits>
bool strips_match(const Scene& scene) {
    constexpr int band = 19;
    constexpr SizeI strip_size{.w = desktop::kScreen.w, .h = band};
    static Canvas<desktop::kScreen, Traits> frame;
    Canvas<strip_size, Traits> strip;
    const auto size = scene.bounds().size;
    frame.set_clear(true);
    scene.draw(CanvasPainter{frame, scene.bounds(), scene.effective_theme()});
    for (int y = 0; y < size.h; y += band) {
        const int rows = std::min(band, size.h - y);
        const RectI window{.pos = {0, y}, .size = {.w = size.w, .h = rows}};
        strip.set_clear(false);
        scene.draw(CanvasPainter{strip, window, scene.effective_theme()});
        for (int row = 0; row < rows; ++row) {
            for (int x = 0; x < size.w; ++x) {
                if (strip.get({x, row}) != frame.get({x, y + row})) {
                    return false;
                }
            }
        }
    }
    return true;
}

void check_replay(Scene& scene) {
    const auto state = [&] {
        return std::array{
            scene.tree.selected(),      scene.tree.scroll_offset(), scene.list.selected(),
            scene.list.scroll_offset(), scene.tree.visible_count(),
        };
    };
    const auto before = state();
    const auto* focus = scene.focused_widget();
    const auto* theme = scene.theme();
    scene.set_theme(&visor::ui::kLightTheme);
    VISOR_CHECK(strips_match<Mono1Traits>(scene));
    VISOR_CHECK_EQ(state(), before);
    scene.set_theme(theme);
    VISOR_CHECK(strips_match<Xrgb8888Traits>(scene));
    VISOR_CHECK_EQ(state(), before);
    VISOR_CHECK_EQ(scene.focused_widget(), focus);
}

void check_desktop_actions() {
    Scene scene;
    VISOR_CHECK(scene.initialize());
    scene.click(center(scene.path.bounds()));
    key(scene, 'X');
    key(scene, host::kKeyEscape);
    VISOR_CHECK_EQ(scene.path.text(), desktop::kHome);
    key(scene, 'Y');
    key(scene, host::kKeyEnter);
    VISOR_CHECK_EQ(scene.status(), "PATH SUBMITTED");
    key(scene, 'Z');
    key(scene, host::kKeyEscape);
    VISOR_CHECK_EQ(scene.path.text(), "/studio/projectsY");

    scene.tree.set_expanded(2, false);
    scene.tree.select(3);
    VISOR_CHECK_EQ(scene.tree.selected(), 2);
    scene.tree.select(16);
    VISOR_CHECK_EQ(scene.list.selected(), 16);
    const auto list_at = center(scene.list.bounds());
    const auto wheel = host::PointerWheel{.dy = -1, .pos = list_at};
    dispatch_event(scene, scene.input, wheel, 0, false);
    VISOR_CHECK(scene.tree.scroll_offset() > 0);
    VISOR_CHECK(scene.list.scroll_offset() > 0);
    check_replay(scene);

    const int row = scene.list.row_at(list_at);
    scene.click(list_at, host::kPointerSecondary);
    VISOR_CHECK(scene.menu.is_open());
    VISOR_CHECK_EQ(scene.list.selected(), row);
    check_replay(scene);
    scene.click(center(scene.reset.bounds()));
    VISOR_CHECK(!scene.menu.is_open());
    VISOR_CHECK(!scene.dialog.is_open());

    const auto task = scene.reset.bounds();
    scene.click(task.pos + PointI{task.size.w - 1, task.size.h - 1}, host::kPointerSecondary);
    VISOR_CHECK(scene.menu.is_open());
    VISOR_CHECK(scene.layout({.w = 363, .h = 225}, 1));
    const auto menu = scene.menu.bounds();
    VISOR_CHECK_EQ(visor::base::intersect(scene.bounds(), menu), menu);
    key(scene, host::kKeyEscape);
    VISOR_CHECK(!scene.menu.is_open());
    scene.click(center(scene.reset.bounds()));
    VISOR_CHECK(scene.dialog.is_open());
    const auto* theme = scene.theme();
    scene.click(center(scene.theme_button.bounds()));
    VISOR_CHECK_EQ(scene.theme(), theme);
    VISOR_CHECK(scene.dialog.is_open());
    check_replay(scene);
    VISOR_CHECK(scene.layout(desktop::kScreen, 2));
    VISOR_CHECK_EQ(center(scene.dialog.bounds()), center(scene.bounds()));
    scene.click(center(scene.dialog.confirm_bounds()));
    VISOR_CHECK(!scene.dialog.is_open());
    VISOR_CHECK_EQ(scene.focused_widget(), &scene.reset);
    VISOR_CHECK_EQ(scene.list.scroll_offset(), 0);
    VISOR_CHECK_EQ(scene.tree.scroll_offset(), 0);
    VISOR_CHECK_EQ(scene.list.selected(), 0);
    VISOR_CHECK_EQ(scene.tree.selected(), 0);
}

} // namespace

void run_desktop_tests() {
    check_layout();
    check_desktop_actions();
}
