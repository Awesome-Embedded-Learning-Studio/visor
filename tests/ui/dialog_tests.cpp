#include "cases.hpp"
#include "testing.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/helpers/rect_helper.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/primitives/rectangle/rectangle.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/button/button.hpp"
#include "visor/ui/widgets/confirm_dialog/confirm_dialog.hpp"
#include "visor/ui/widgets/context_menu/context_menu.hpp"
#include "visor/ui/widgets/popup_layer/popup_layer.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::ui::ConfirmDialog;
using visor::ui::ContextMenu;
using visor::ui::kDefaultBitmapFont;
namespace host = visor::host;

constexpr RectI kScreen{.pos = {4, 3}, .size = {.w = 266, .h = 124}};
constexpr std::array kCommands{
    ContextMenu::Item{.label = "Open"},
    ContextMenu::Item{.label = "Move", .enabled = false},
    ContextMenu::Item{.label = "Delete"},
};

PointI center(RectI area) {
    return {area.pos.x + (area.size.w / 2), area.pos.y + (area.size.h / 2)};
}

struct Scene {
    visor::ui::Rectangle desktop{kScreen};
    visor::ui::Button source{kScreen};
    visor::ui::PopupLayer layer{kScreen};
    visor::ui::InputRouter input;
    ContextMenu menu{layer, kDefaultBitmapFont};
    ConfirmDialog dialog{layer, kDefaultBitmapFont};
    int source_clicks = 0;
    int actions = 0;
    std::size_t index = 0;
    int answers = 0;
    bool confirmed = false;

    Scene() {
        VISOR_CHECK(desktop.add_child(&source));
        VISOR_CHECK(desktop.add_child(&layer));
        source.set_focused(true);
        source.set_on_activate(
            [](visor::ui::Button&, void* data) { ++static_cast<Scene*>(data)->source_clicks; },
            this);
        input.set_on_context_menu(
            [](visor::ui::Widget& target, const host::PointerDown& event, void* data) {
                auto& scene = *static_cast<Scene*>(data);
                VISOR_CHECK_EQ(&target, &scene.source);
                VISOR_CHECK(scene.menu.open(event.pos, kCommands));
            },
            this);
        menu.set_on_activate(
            [](ContextMenu& self, std::size_t choice, void* data) {
                auto& scene = *static_cast<Scene*>(data);
                VISOR_CHECK(!self.is_open());
                VISOR_CHECK(scene.source.focused());
                ++scene.actions;
                scene.index = choice;
                if (choice == 2) {
                    VISOR_CHECK(scene.dialog.open("Delete file?", 1, "Delete", "Cancel"));
                }
            },
            this);
        dialog.set_on_result(
            [](ConfirmDialog& self, bool result, void* data) {
                auto& scene = *static_cast<Scene*>(data);
                VISOR_CHECK(!self.is_open());
                VISOR_CHECK(scene.source.focused());
                ++scene.answers;
                scene.confirmed = result;
            },
            this);
    }

    void send(const host::Event& event) {
        visor::ui::dispatch_event(desktop, input, event, 0, false);
    }

    void key(std::uint32_t code) {
        send(host::KeyDown{.code = code});
        send(host::KeyUp{.code = code});
    }

    void click(PointI at, std::uint32_t button = host::kPointerPrimary) {
        send(host::PointerDown{.button = button, .pos = at});
        send(host::PointerUp{.button = button, .pos = at});
    }
};

void check_context_clicks() {
    Scene scene;
    auto& menu = scene.menu;
    VISOR_CHECK(!menu.open({}, {}));
    scene.click({269, 126}, host::kPointerSecondary);
    VISOR_CHECK(menu.focused());
    VISOR_CHECK_EQ(visor::base::intersect(kScreen, menu.bounds()), menu.bounds());
    VISOR_CHECK_EQ(menu.highlighted(), 0);
    VISOR_CHECK(!menu.open({}, kCommands));
    VISOR_CHECK(!scene.dialog.open("Busy"));
    VISOR_CHECK(menu.item_bounds(kCommands.size()).is_empty());
    const auto first = center(menu.item_bounds(0));
    const auto last = center(menu.item_bounds(2));
    scene.click(center(menu.item_bounds(1)));
    scene.click(first, host::kPointerSecondary);
    scene.send(host::PointerDown{.button = host::kPointerPrimary, .pos = first});
    scene.send(host::PointerMove{.pos = last});
    VISOR_CHECK_EQ(menu.highlighted(), 2);
    scene.send(host::PointerUp{.button = host::kPointerPrimary, .pos = last});
    VISOR_CHECK(menu.is_open());
    VISOR_CHECK_EQ(scene.actions, 0);
    scene.click(first);
    VISOR_CHECK_EQ(scene.actions, 1);
    VISOR_CHECK_EQ(scene.index, 0U);
    VISOR_CHECK(!menu.is_open());
    VISOR_CHECK(menu.item_bounds(0).is_empty());
    scene.click({269, 126}, host::kPointerSecondary);
    scene.click(kScreen.pos);
    VISOR_CHECK(!menu.is_open());
    VISOR_CHECK(scene.source.focused());
    VISOR_CHECK_EQ(scene.source_clicks, 0);
    VISOR_CHECK_EQ(scene.actions, 1);
}

void check_modal_handoff() {
    Scene scene;
    VISOR_CHECK(scene.menu.open(kScreen.pos, kCommands));
    scene.key(host::kKeyDown);
    VISOR_CHECK_EQ(scene.menu.highlighted(), 2);
    scene.key(host::kKeyUp);
    VISOR_CHECK_EQ(scene.menu.highlighted(), 0);
    scene.key(host::kKeyDown);
    scene.send(host::KeyDown{.code = host::kKeyEnter});
    // Repeating the command's Enter cannot accept the question it just opened.
    scene.send(host::KeyDown{.code = host::kKeyEnter});
    scene.send(host::KeyUp{.code = host::kKeyEnter});
    VISOR_CHECK_EQ(scene.actions, 1);
    VISOR_CHECK_EQ(scene.index, 2U);
    VISOR_CHECK_EQ(scene.answers, 0);
    VISOR_CHECK(scene.dialog.focused());
    scene.click(kScreen.pos);
    scene.click(kScreen.pos, host::kPointerSecondary);
    scene.key(host::kKeyTab);
    VISOR_CHECK(scene.dialog.focused());
    scene.key(host::kKeyRight);
    scene.key(host::kKeyEnter);
    VISOR_CHECK_EQ(scene.answers, 1);
    VISOR_CHECK(!scene.confirmed);
    VISOR_CHECK(scene.source.focused());
    VISOR_CHECK(scene.dialog.open("Proceed?"));
    scene.key(host::kKeyEnter);
    VISOR_CHECK_EQ(scene.answers, 2);
    VISOR_CHECK(scene.confirmed);
    VISOR_CHECK(scene.dialog.open("Proceed?"));
    scene.key(host::kKeyEscape);
    VISOR_CHECK_EQ(scene.answers, 3);
    VISOR_CHECK(!scene.confirmed);
    VISOR_CHECK_EQ(scene.source_clicks, 0);
}

void check_menu_viewport() {
    Scene scene;
    auto& menu = scene.menu;
    constexpr std::array<ContextMenu::Item, 1> disabled{{{.label = "Busy", .enabled = false}}};
    VISOR_CHECK(menu.open({-200, -200}, disabled));
    VISOR_CHECK_EQ(menu.bounds().pos, kScreen.pos);
    VISOR_CHECK_EQ(menu.highlighted(), -1);
    scene.key(host::kKeyDown);
    scene.key(host::kKeyEnter);
    VISOR_CHECK(menu.is_open());
    scene.key(host::kKeyEscape);
    VISOR_CHECK(!menu.is_open());
    VISOR_CHECK(menu.open({269, 126}, kCommands));
    const auto original = menu.item_bounds(0);
    menu.relayout(2);
    VISOR_CHECK_EQ(menu.item_bounds(0).size.h, 2 * original.size.h);
    VISOR_CHECK_EQ(menu.item_bounds(0).size.w, 2 * original.size.w);
    const RectI small{.pos = {7, 11}, .size = {.w = 44, .h = 35}};
    scene.layer.set_bounds(small);
    menu.relayout(1);
    VISOR_CHECK_EQ(visor::base::intersect(menu.bounds(), small), menu.bounds());
    VISOR_CHECK(menu.item_bounds(2).is_empty());
    scene.key(host::kKeyDown);
    VISOR_CHECK_EQ(menu.highlighted(), 2);
    VISOR_CHECK(menu.item_bounds(0).is_empty());
    VISOR_CHECK(!menu.item_bounds(2).is_empty());
    scene.send(host::PointerWheel{
        .dy = std::numeric_limits<std::int32_t>::min(),
        .pos = center(menu.item_bounds(1)),
    });
    VISOR_CHECK(!menu.item_bounds(0).is_empty());
    VISOR_CHECK(menu.item_bounds(2).is_empty());
    scene.click(center(menu.item_bounds(0)));
    VISOR_CHECK_EQ(scene.actions, 1);
    VISOR_CHECK_EQ(scene.index, 0U);
}

void check_dialog_geometry() {
    Scene scene;
    auto& dialog = scene.dialog;
    VISOR_CHECK(dialog.open("Proceed?"));
    const auto initial = dialog.confirm_bounds();
    dialog.relayout(2);
    VISOR_CHECK_EQ(center(dialog.bounds()), center(kScreen));
    VISOR_CHECK_EQ(dialog.confirm_bounds().size.w, 2 * initial.size.w);
    VISOR_CHECK_EQ(dialog.confirm_bounds().size.h, 2 * initial.size.h);
    const auto yes = center(dialog.confirm_bounds());
    const auto no = center(dialog.cancel_bounds());
    scene.send(host::PointerDown{.button = host::kPointerPrimary, .pos = yes});
    scene.send(host::PointerUp{.button = host::kPointerPrimary, .pos = no});
    scene.click(yes, host::kPointerSecondary);
    VISOR_CHECK_EQ(scene.answers, 0);
    scene.click(no);
    VISOR_CHECK_EQ(scene.answers, 1);
    VISOR_CHECK(!scene.confirmed);
    VISOR_CHECK(dialog.open("A long message on a narrow screen", 2));
    constexpr RectI narrow{.pos = {7, 11}, .size = {.w = 83, .h = 64}};
    scene.layer.set_bounds(narrow);
    dialog.relayout(2);
    VISOR_CHECK_EQ(visor::base::intersect(narrow, dialog.bounds()), dialog.bounds());
    VISOR_CHECK(!dialog.confirm_bounds().is_empty());
    VISOR_CHECK(!dialog.cancel_bounds().is_empty());
    VISOR_CHECK(visor::base::intersect(dialog.confirm_bounds(), dialog.cancel_bounds()).is_empty());
    visor::canvas::Canvas<{.w = 96, .h = 80}, visor::canvas::Xrgb8888Traits> frame;
    const auto& theme = visor::ui::kColorTheme;
    scene.desktop.set_theme(&theme);
    const visor::ui::CanvasPainter painter{frame, theme};
    dialog.draw(painter);
    const auto button = dialog.confirm_bounds();
    const PointI probe{button.pos.x + 2, button.pos.y + 2};
    VISOR_CHECK_EQ(frame.get(probe), theme.accent.argb);
    scene.key(host::kKeyRight);
    dialog.draw(painter);
    VISOR_CHECK_EQ(frame.get(probe), theme.background.argb);
    scene.click(probe);
    VISOR_CHECK_EQ(scene.answers, 2);
    VISOR_CHECK(scene.confirmed);
    VISOR_CHECK(!dialog.is_open());
    VISOR_CHECK(dialog.confirm_bounds().is_empty());
}

} // namespace

// NOLINTNEXTLINE(misc-use-internal-linkage) -- registry entry, called from main.cpp.
void run_dialog_tests() {
    check_context_clicks();
    check_modal_handoff();
    check_menu_viewport();
    check_dialog_geometry();
}
