#include "cases.hpp"
#include "testing.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/runtime/dirty_regions.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/widgets/list_view/list_view.hpp"
#include "visor/ui/widgets/scroll_view/scroll_view.hpp"
#include "visor/ui/widgets/tree_view/tree_view.hpp"

#include <array>
#include <limits>
#include <span>

namespace {

namespace host = visor::host;
using visor::base::PointI;
using visor::base::RectI;
using visor::canvas::ColorRole;
using visor::ui::CanvasPainter;
using visor::ui::dispatch_event;
using visor::ui::InputRouter;
using visor::ui::kDefaultBitmapFont;
using visor::ui::ListView;
using visor::ui::RowView;
using visor::ui::ScrollView;
using visor::ui::TreeView;
using visor::ui::ViewRow;

constexpr RectI kBox{.pos = {4, 3}, .size = {.w = 56, .h = 24}};
constexpr int kMax = std::numeric_limits<int>::max();
constexpr int kMin = std::numeric_limits<int>::min();
constexpr std::array kRows{
    ViewRow{.text = "ROOT", .expanded = true}, ViewRow{.text = "DIR", .depth = 1, .expanded = true},
    ViewRow{.text = "A", .depth = 2},          ViewRow{.text = "B", .depth = 2},
    ViewRow{.text = "C", .depth = 1},          ViewRow{.text = "OTHER", .expanded = true},
    ViewRow{.text = "D", .depth = 1},          ViewRow{.text = "END"},
};

class Document final : public ScrollView {
  public:
    using ScrollView::ScrollView;
    PointI last{-1, -1};

  protected:
    void draw_content(const visor::ui::Painter& painter) const noexcept override {
        painter.fill({.pos = {-3, -3}, .size = {.w = 100, .h = 200}}, ColorRole::Foreground);
        painter.plot({1, 10}, ColorRole::Background);
    }

    void on_content_down(PointI point, host::Modifiers /*modifiers*/) noexcept override {
        last = point;
    }
};

void check_document() {
    Document view{kBox, 100};
    visor::ui::DirtyRegions dirty;
    view.set_dirty_sink(&dirty);
    view.set_scroll_offset(7);
    VISOR_CHECK(dirty.touches(kBox));
    dirty.clear();
    view.on_pointer_down({5, 6}, {});
    VISOR_CHECK_EQ(view.last, (PointI{1, 10}));
    view.on_pointer_down({4, 27}, {});
    VISOR_CHECK_EQ(view.last, (PointI{1, 10}));
    visor::canvas::Canvas<{.w = 64, .h = 32}> frame;
    view.draw(CanvasPainter{frame});
    VISOR_CHECK(!frame.get({5, 6}));
    VISOR_CHECK(frame.get({5, 5}));
    VISOR_CHECK(frame.get({51, 26}));
    VISOR_CHECK(!frame.get({56, 26})); // Below the thumb, not document ink.
    VISOR_CHECK(!frame.get({3, 3}));
    VISOR_CHECK(!frame.get({4, 27}));
    VISOR_CHECK_EQ(dirty.count(), 0U);

    view.set_content_height(6);
    VISOR_CHECK_EQ(view.scroll_offset(), 0);
    VISOR_CHECK_EQ(view.viewport(), kBox);
    VISOR_CHECK(view.thumb_bounds().is_empty());
    VISOR_CHECK(!view.content_at({4, 9}));
    view.draw(CanvasPainter{frame});
    VISOR_CHECK(frame.get({59, 8}));
    VISOR_CHECK(!frame.get({4, 9}));
    view.set_content_height(-8);
    VISOR_CHECK_EQ(view.content_height(), 0);
    VISOR_CHECK(!view.content_at(kBox.pos));
}

void check_scrolling() {
    ScrollView view{kBox, 100};
    InputRouter input;
    dispatch_event(view, input, host::PointerWheel{.dy = 2, .pos = {5, 5}}, 0, false);
    VISOR_CHECK_EQ(view.scroll_offset(), 24);
    dispatch_event(view, input, host::PointerWheel{.dy = -1, .pos = {5, 27}}, 0, false);
    VISOR_CHECK_EQ(view.scroll_offset(), 24);
    view.on_pointer_wheel({.dy = kMax, .pos = kBox.pos});
    VISOR_CHECK_EQ(view.scroll_offset(), 76);
    view.on_pointer_wheel({.dy = kMin, .pos = kBox.pos});
    VISOR_CHECK_EQ(view.scroll_offset(), 0);

    dispatch_event(view, input, host::PointerDown{.button = host::kPointerPrimary, .pos = {54, 6}},
                   0, false);
    VISOR_CHECK_EQ(input.press_owner(), &view);
    dispatch_event(view, input, host::PointerMove{.pos = {-20, 14}}, 0, false);
    VISOR_CHECK_EQ(view.scroll_offset(), 38);
    dispatch_event(view, input, host::PointerUp{.button = host::kPointerPrimary, .pos = {90, kMax}},
                   0, false);
    VISOR_CHECK_EQ(view.scroll_offset(), 76);
    view.on_pointer_move({54, 0});
    VISOR_CHECK_EQ(view.scroll_offset(), 76);
    view.on_pointer_down({53, 4}, {}); // Above the thumb: one page up.
    VISOR_CHECK_EQ(view.scroll_offset(), 52);
    view.on_pointer_down(view.thumb_bounds().pos, {});
    view.on_pointer_cancel();
    view.on_pointer_move({54, kMin});
    VISOR_CHECK_EQ(view.scroll_offset(), 52);
    view.on_pointer_down(view.thumb_bounds().pos, {});
    view.on_pointer_up({54, kMin});
    VISOR_CHECK_EQ(view.scroll_offset(), 0);
    view.set_scroll_offset(1);
    view.on_pointer_down(view.thumb_bounds().pos, {});
    view.on_pointer_up(view.thumb_bounds().pos);
    VISOR_CHECK_EQ(view.scroll_offset(), 1);
    view.on_pointer_down(view.thumb_bounds().pos, {});
    view.on_pointer_up({54, 0});
    VISOR_CHECK_EQ(view.scroll_offset(), 0);
}

void check_rows(RowView& view) {
    InputRouter input;
    VISOR_CHECK_EQ(view.selected(), -1);
    VISOR_CHECK_EQ(view.visible_count(), 8);
    VISOR_CHECK_EQ(view.child_count(), 0U);
    view.on_pointer_wheel({.dy = 1, .pos = kBox.pos});
    VISOR_CHECK_EQ(view.scroll_offset(), 10);
    VISOR_CHECK_EQ(view.row_at({4, 3}), 1);
    VISOR_CHECK_EQ(view.row_at({51, 26}), 3); // A partially visible row is still interactive.
    VISOR_CHECK_EQ(view.row_at({52, 13}), -1);
    VISOR_CHECK_EQ(view.row_at({4, 27}), -1);
    VISOR_CHECK_EQ(view.row_at({4, 2}), -1);
    view.on_pointer_down({4, 27}, {});
    VISOR_CHECK_EQ(view.selected(), -1);
    dispatch_event(view, input, host::PointerDown{.button = host::kPointerPrimary, .pos = {48, 26}},
                   0, false);
    dispatch_event(view, input, host::PointerUp{.button = host::kPointerPrimary, .pos = {48, 26}},
                   0, false);
    VISOR_CHECK_EQ(view.selected(), 3);
    VISOR_CHECK_EQ(view.scroll_offset(), 16);
    VISOR_CHECK(view.focused());
    for (int i = 4; i < 8; ++i) {
        dispatch_event(view, input, host::KeyDown{.code = host::kKeyDown}, 0, false);
        VISOR_CHECK_EQ(view.selected(), i);
        VISOR_CHECK_EQ(view.row_at({48, 26}), i);
    }
    view.on_key_down(host::kKeyDown, {});
    VISOR_CHECK_EQ(view.selected(), 7);
    VISOR_CHECK_EQ(view.scroll_offset(), 56);
    for (int i = 0; i < 10; ++i) {
        view.on_key_down(host::kKeyUp, {});
    }
    VISOR_CHECK_EQ(view.selected(), 0);
    VISOR_CHECK_EQ(view.scroll_offset(), 0);
    view.select(7);
    view.set_bounds({.pos = {10, 10}, .size = {.w = 96, .h = 9}});
    VISOR_CHECK_EQ(view.row_at({13, 10}), 7);
    view.set_scale(2);
    view.set_row_height(20);
    VISOR_CHECK_EQ(view.viewport().size.w, 80);
    VISOR_CHECK_EQ(view.row_at({13, 10}), 7);
    view.set_bounds(kBox);
    view.set_scale(1);
    view.set_row_height(10);
}

void check_shared_table() {
    auto rows = kRows;
    std::array<int, kRows.size()> indices{};
    ListView list{kBox, kDefaultBitmapFont, 10};
    TreeView tree{kBox, kDefaultBitmapFont, 10};
    list.set_rows(rows);
    VISOR_CHECK(tree.set_rows(rows, indices));
    check_rows(list);
    check_rows(tree);
    int reports = 0;
    tree.set_on_change([](int, void* context) noexcept { ++*static_cast<int*>(context); },
                       &reports);
    tree.select(3);
    tree.set_expanded(1, false);
    VISOR_CHECK_EQ(tree.selected(), 1);
    VISOR_CHECK_EQ(tree.visible_count(), 6);
    VISOR_CHECK_EQ(tree.row_at({4, 3}), 1);
    VISOR_CHECK_EQ(tree.row_at({4, 13}), 4);
    tree.select(2);
    tree.select(3);
    VISOR_CHECK_EQ(tree.selected(), 1);
    VISOR_CHECK_EQ(reports, 2);
    tree.on_key_down(host::kKeyDown, {});
    VISOR_CHECK_EQ(tree.selected(), 4);
    tree.on_key_down(host::kKeyLeft, {});
    VISOR_CHECK_EQ(tree.selected(), 0);
    tree.on_key_down(host::kKeyLeft, {});
    VISOR_CHECK(!tree.expanded(0));
    VISOR_CHECK_EQ(tree.visible_count(), 4);
    VISOR_CHECK_EQ(tree.row_at({4, 13}), 5);
    tree.on_key_down(host::kKeyRight, {});
    VISOR_CHECK(tree.expanded(0));
    VISOR_CHECK(!tree.expanded(1));
    tree.on_key_down(host::kKeyRight, {});
    VISOR_CHECK_EQ(tree.selected(), 1);
    tree.on_pointer_down({17, 13}, {});
    VISOR_CHECK(tree.expanded(1));
    tree.on_key_down(host::kKeyRight, {});
    VISOR_CHECK_EQ(tree.selected(), 2);
    tree.set_expanded(0, false);
    VISOR_CHECK_EQ(tree.selected(), 0);
    VISOR_CHECK_EQ(tree.scroll_offset(), 0);
    VISOR_CHECK_EQ(list.visible_count(), 8);
    VISOR_CHECK_EQ(list.selected(), 7);
    list.set_rows(std::span{rows}.first(2));
    VISOR_CHECK_EQ(list.selected(), -1);
    VISOR_CHECK_EQ(list.scroll_offset(), 0);
    VISOR_CHECK_EQ(list.row_at({4, 23}), -1);
    tree.select(7);
    VISOR_CHECK(tree.set_rows(std::span{rows}.first(3), indices));
    VISOR_CHECK_EQ(tree.selected(), -1);
    VISOR_CHECK_EQ(tree.visible_count(), 1);
    VISOR_CHECK_EQ(tree.scroll_offset(), 0);
}

void check_degenerate_views() {
    auto rows = kRows;
    std::array<int, kRows.size()> indices{};
    TreeView tree{kBox, kDefaultBitmapFont, -1, 0};
    VISOR_CHECK_EQ(tree.row_height(), 1);
    VISOR_CHECK_EQ(tree.scale(), 1);
    VISOR_CHECK(tree.set_rows(rows, indices));
    tree.select(2);
    VISOR_CHECK(!tree.set_rows(rows, std::span{indices}.first(2)));
    VISOR_CHECK_EQ(tree.visible_count(), 0);
    VISOR_CHECK_EQ(tree.selected(), -1);
    rows[0].depth = -1;
    VISOR_CHECK(!tree.set_rows(rows, indices));
    rows[0].depth = 0;
    rows[1].depth = 2;
    VISOR_CHECK(!tree.set_rows(rows, indices));
    VISOR_CHECK(tree.set_rows({}, {}));
    tree.on_key_down(host::kKeyDown, {});
    tree.set_expanded(kMax, true);
    VISOR_CHECK_EQ(tree.selected(), -1);

    ListView list{{}, kDefaultBitmapFont, kMax};
    list.set_rows(kRows);
    list.set_scroll_offset(kMax);
    VISOR_CHECK_EQ(list.scroll_offset(), 0);
    VISOR_CHECK_EQ(list.row_at({0, 0}), -1);
    list.set_bounds({.pos = {3, 3}, .size = {.w = 1, .h = 1}});
    list.on_pointer_wheel({.dy = kMax, .pos = {3, 3}});
    VISOR_CHECK_EQ(list.row_at({3, 3}), 7);
    list.set_visible(false);
    VISOR_CHECK_EQ(list.row_at({3, 3}), -1);
    list.set_visible(true);
    list.set_row_height(1);
    VISOR_CHECK_EQ(list.scroll_offset(), 7);
    list.set_bounds(kBox);
    VISOR_CHECK_EQ(list.scroll_offset(), 0);
}

void check_long_list() {
    std::array<ViewRow, 4096> rows{};
    rows.back().text = "END";
    ListView list{kBox, kDefaultBitmapFont, 10};
    list.set_rows(rows);
    list.select(4095);
    VISOR_CHECK_EQ(list.row_at({50, 26}), 4095);
    VISOR_CHECK_EQ(list.child_count(), 0U);
    visor::canvas::Canvas<{.w = 64, .h = 32}> frame;
    list.draw(CanvasPainter{frame});
    VISOR_CHECK(frame.get({50, 26}));
    VISOR_CHECK(!frame.get({50, 16}));
    VISOR_CHECK(!frame.get({50, 27}));
    VISOR_CHECK_EQ(list.scroll_offset(), 40936);
    VISOR_CHECK_EQ(list.selected(), 4095);
}

} // namespace

void run_view_tests() {
    check_document();
    check_scrolling();
    check_shared_table();
    check_degenerate_views();
    check_long_list();
}
