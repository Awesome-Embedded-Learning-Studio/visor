/**
 * @file desktop_scene.hpp
 * @brief A file browser and task bar backed only by in-memory sample rows.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/shapes/shapes.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/button/button.hpp"
#include "visor/ui/widgets/confirm_dialog/confirm_dialog.hpp"
#include "visor/ui/widgets/context_menu/context_menu.hpp"
#include "visor/ui/widgets/list_view/list_view.hpp"
#include "visor/ui/widgets/popup_layer/popup_layer.hpp"
#include "visor/ui/widgets/textbox/textbox.hpp"
#include "visor/ui/widgets/tree_view/tree_view.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace visor::demo::desktop {

using base::PointI;
using base::RectI;
using base::SizeI;
using canvas::ColorRole;
using canvas::Ink;
using ui::kDefaultBitmapFont;
using ui::ViewRow;

inline constexpr SizeI kScreen{.w = 1024, .h = 680};
inline constexpr int kRowHeight = 17;
inline constexpr std::string_view kHome = "/studio/projects";

inline constexpr ui::Theme kNight{
    .background = Ink::from_rgb(0x101625),
    .foreground = Ink::from_rgb(0xe8edf7),
    .muted = Ink::from_rgb(0xa7b9d6),
    .accent = Ink::from_rgb(0x64efd1),
    .on_accent = Ink::from_rgb(0x101625),
    .border = Ink::from_rgb(0x42516d),
    .disabled = Ink::from_rgb(0x77839c),
};
inline constexpr ui::Theme kDay{
    .background = Ink::from_rgb(0xfbfbf6),
    .foreground = Ink::from_rgb(0x121e30),
    .muted = Ink::from_rgb(0x536587),
    .accent = Ink::from_rgb(0x325dc5),
    .on_accent = Ink::white(),
    .border = Ink::from_rgb(0x9aafc8),
    .disabled = Ink::from_rgb(0x7c8da5),
};

// A single preorder model drives both panes. Collapsing a branch affects only
// the tree's visible index, never the flat list or the lifetime of a label.
inline constexpr std::array kItems{
    ViewRow{.text = "STUDIO", .depth = 0, .expanded = true},
    ViewRow{.text = "PROJECTS", .depth = 1, .expanded = true},
    ViewRow{.text = "ORBIT", .depth = 2, .expanded = true},
    ViewRow{.text = "landscape.ppm", .depth = 3},
    ViewRow{.text = "sky.palette", .depth = 3},
    ViewRow{.text = "horizon.map", .depth = 3},
    ViewRow{.text = "STATION", .depth = 2, .expanded = true},
    ViewRow{.text = "controls.cpp", .depth = 3},
    ViewRow{.text = "screen.hpp", .depth = 3},
    ViewRow{.text = "FONTS", .depth = 1, .expanded = true},
    ViewRow{.text = "tiny.bdf", .depth = 2},
    ViewRow{.text = "icons.bdf", .depth = 2},
    ViewRow{.text = "MONO", .depth = 1, .expanded = true},
    ViewRow{.text = "meter.pbm", .depth = 2},
    ViewRow{.text = "badge.pbm", .depth = 2},
    ViewRow{.text = "NOTES", .depth = 1, .expanded = true},
    ViewRow{.text = "colors.txt", .depth = 2},
    ViewRow{.text = "layout.txt", .depth = 2},
    ViewRow{.text = "readme.txt", .depth = 1},
};

/** @brief An in-memory desktop. The window, snapshot and tests share this tree. */
class Scene final : public ui::Widget {
    std::array<ViewRow, kItems.size()> rows_ = kItems;
    std::array<int, kItems.size()> indices_{};
    ui::TextBox::PathBuffer checkpoint_{};
    ui::PopupLayer layer_{{}};

  public:
    /** @brief Constructs the controls before wiring their callbacks in initialize(). */
    Scene() noexcept : Widget(RectI{}) {}

    ui::InputRouter input;
    ui::TextBox path{{}, kDefaultBitmapFont, checkpoint_};
    ui::Button theme_button{RectI{}};
    ui::TreeView tree{{}, kDefaultBitmapFont, kRowHeight};
    ui::ListView list{{}, kDefaultBitmapFont, kRowHeight};
    ui::Button files{RectI{}};
    ui::Button preview{RectI{}};
    ui::Button reset{RectI{}};
    ui::ContextMenu menu{layer_, kDefaultBitmapFont};
    ui::ConfirmDialog dialog{layer_, kDefaultBitmapFont};

    /** @return True once the tree, data views and initial layout are ready. */
    [[nodiscard]] bool initialize(SizeI size = kScreen, int scale = 2) noexcept {
        if (!add_child(&path) || !add_child(&theme_button) || !add_child(&tree) ||
            !add_child(&list) || !add_child(&files) || !add_child(&preview) || !add_child(&reset) ||
            !add_child(&layer_) || !tree.set_rows(rows_, indices_) || !path.set_text(kHome) ||
            !layout(size, scale)) {
            return false;
        }
        list.set_rows(rows_);
        tree.select(3);
        list.select(3);
        set_theme(&kNight);
        preview.set_outlined(true);
        reset.set_outlined(true);
        theme_button.set_outlined(true);
        for (auto* button : {&files, &preview, &reset, &theme_button}) {
            button->set_on_activate(
                [](ui::Button& task, void* context) {
                    static_cast<Scene*>(context)->activate(task);
                },
                this);
        }
        path.set_on_submit(
            [](ui::TextBox&, void* context) {
                static_cast<Scene*>(context)->report("PATH SUBMITTED");
            },
            this);
        tree.set_on_change(
            [](int index, void* context) noexcept {
                static_cast<Scene*>(context)->list.select(index);
            },
            this);
        list.set_on_change(
            [](int, void* context) noexcept { static_cast<Scene*>(context)->report("SELECTED"); },
            this);
        input.set_on_context_menu(
            [](ui::Widget& target, const host::PointerDown& event, void* context) {
                static_cast<Scene*>(context)->open_menu(target, event.pos);
            },
            this);
        menu.set_on_activate(
            [](ui::ContextMenu&, std::size_t index, void* context) {
                auto& scene = *static_cast<Scene*>(context);
                if (scene.menu_task_ != nullptr) {
                    scene.activate(index == 0 ? *scene.menu_task_ : scene.theme_button);
                } else {
                    scene.activate(index == 0 ? scene.preview : scene.reset);
                }
            },
            this);
        dialog.set_on_result(
            [](ui::ConfirmDialog&, bool confirmed, void* context) {
                auto& scene = *static_cast<Scene*>(context);
                if (confirmed) {
                    scene.tree.select(0);
                    scene.list.select(0);
                    scene.tree.set_scroll_offset(0);
                    scene.list.set_scroll_offset(0);
                }
                scene.report(confirmed ? "VIEW RESET" : "RESET CANCELED");
            },
            this);
        return true;
    }

    /**
     * @brief Reflows an existing scene without reconstructing the controls.
     * @return False for unsupported scales or a viewport below 320 by 208 logical pixels.
     */
    [[nodiscard]] bool layout(SizeI size, int scale) noexcept {
        if ((scale != 1 && scale != 2) || size.w < 320 * scale || size.h < 208 * scale) {
            return false;
        }
        scale_ = scale;
        set_bounds({.size = size});
        layer_.set_bounds(bounds());
        const int pad = 16 * scale;
        const int gap = 12 * scale;
        const int button_h = 24 * scale;
        const int header_y = 14 * scale;
        const int theme_x = size.w - (80 * scale);
        const int path_x = 116 * scale;
        path.set_bounds(box(path_x, header_y, theme_x - gap - path_x, button_h));
        path.set_scale(scale);
        theme_button.set_bounds(box(theme_x, header_y, 64 * scale, button_h));
        theme_button.set_label("THEME", kDefaultBitmapFont, scale);

        const int pane_y = 80 * scale;
        const int pane_h = size.h - (170 * scale);
        const int pane_w = (size.w - (2 * pad) - gap) / 2;
        const int list_x = pad + pane_w + gap;
        tree.set_bounds(box(pad, pane_y, pane_w, pane_h));
        list.set_bounds(box(list_x, pane_y, size.w - pad - list_x, pane_h));
        tree.set_scale(scale);
        tree.set_row_height(kRowHeight * scale);
        list.set_scale(scale);
        list.set_row_height(kRowHeight * scale);

        const int task_y = size.h - (40 * scale);
        const int task_gap = 8 * scale;
        const int task_x = 76 * scale;
        const int task_w = (size.w - task_x - pad - (2 * task_gap)) / 3;
        const int last_x = task_x + (2 * (task_w + task_gap));
        files.set_bounds(box(task_x, task_y, task_w, button_h));
        preview.set_bounds(box(task_x + task_w + task_gap, task_y, task_w, button_h));
        reset.set_bounds(box(last_x, task_y, size.w - pad - last_x, button_h));
        files.set_label("FILES", kDefaultBitmapFont, scale);
        preview.set_label("PREVIEW", kDefaultBitmapFont, scale);
        reset.set_label("RESET", kDefaultBitmapFont, scale);
        menu.relayout(scale);
        dialog.relayout(scale);
        return true;
    }

    /** @brief Sends a complete click through normal pointer routing. */
    void click(PointI at, std::uint32_t button = host::kPointerPrimary) noexcept {
        ui::dispatch_event(*this, input, host::PointerDown{.button = button, .pos = at}, 0, false);
        ui::dispatch_event(*this, input, host::PointerUp{.button = button, .pos = at}, 0, false);
    }

    /** @return The most recent local action, not a host or filesystem result. */
    [[nodiscard]] std::string_view status() const noexcept { return status_; }

  protected:
    /** @brief Draws the frame and captions behind the interactive controls. */
    void on_draw(const ui::Painter& p) const noexcept override {
        const int s = scale_;
        const auto size = bounds().size;
        const auto caption = [&](int x, int y, std::string_view text, ColorRole color) {
            ui::draw_text(p, {x, y}, kDefaultBitmapFont, text, color, s);
        };
        p.fill(bounds(), ColorRole::Background);
        p.fill(box(16 * s, 18 * s, 10 * s, 4 * s), ColorRole::Accent);
        p.fill(box(16 * s, 21 * s, 23 * s, 13 * s), ColorRole::Accent);
        ui::draw_text(p, {46 * s, 19 * s}, kDefaultBitmapFont, "FILES", ColorRole::Foreground,
                      2 * s);
        p.fill(box(16 * s, 51 * s, size.w - (32 * s), s), ColorRole::Border);
        caption(tree.bounds().pos.x, 64 * s, "TREE VIEW", ColorRole::Accent);
        caption(list.bounds().pos.x, 64 * s, "ALL ITEMS", ColorRole::Accent);
        for (const auto area : {tree.bounds(), list.bounds()}) {
            ui::draw_rect(
                p,
                box(area.pos.x - s, area.pos.y - s, area.size.w + (2 * s), area.size.h + (2 * s)),
                ColorRole::Border, s);
        }
        const int line_y = size.h - (75 * s);
        caption(16 * s, line_y, status_, ColorRole::Muted);
        if (list.selected() >= 0) {
            const auto index = static_cast<std::size_t>(list.selected());
            caption(126 * s, line_y, rows_[index].text, ColorRole::Foreground);
        }
        p.fill(box(16 * s, size.h - (54 * s), size.w - (32 * s), s), ColorRole::Border);
        caption(16 * s, size.h - (32 * s), "TASKS", ColorRole::Muted);
    }

  private:
    static constexpr std::array kTaskMenu{
        ui::ContextMenu::Item{.label = "ACTIVATE"},
        ui::ContextMenu::Item{.label = "SWITCH THEME"},
    };
    static constexpr std::array kRowMenu{
        ui::ContextMenu::Item{.label = "PREVIEW"},
        ui::ContextMenu::Item{.label = "RESET VIEW..."},
    };

    /** @return The specified rectangle in physical scene pixels. */
    [[nodiscard]] static constexpr RectI box(int x, int y, int width, int height) noexcept {
        return {.pos = {x, y}, .size = {.w = width, .h = height}};
    }

    /** @brief Changes the status line only from input callbacks. */
    void report(std::string_view status) noexcept {
        status_ = status;
        invalidate(box(0, bounds().size.h - (76 * scale_), bounds().size.w, 20 * scale_));
    }

    /** @brief Activates one task without spawning a process or reading files. */
    void activate(ui::Button& task) noexcept {
        if (&task == &theme_button) {
            set_theme(theme() == &kNight ? &kDay : &kNight);
        } else if (&task == &reset) {
            if (!dialog.open("RESET SELECTION AND SCROLL?", scale_, "RESET")) {
                report("DIALOG BUSY");
            }
        } else if (&task == &files) {
            if (auto* previous = focused_widget(); previous != nullptr && previous != &list) {
                previous->set_focused(false);
            }
            list.set_focused(true);
            report("FILES");
        } else if (list.selected() >= 0) {
            const auto index = static_cast<std::size_t>(list.selected());
            const bool folder =
                index + 1 < rows_.size() && rows_[index + 1].depth > rows_[index].depth;
            report(folder ? "FOLDER PREVIEW" : "FILE PREVIEW");
        } else {
            report("SELECT AN ITEM");
        }
    }

    /** @brief Only data rows and task buttons own context menus. */
    void open_menu(ui::Widget& target, PointI at) noexcept {
        menu_task_ = nullptr;
        if (&target == &tree || &target == &list) {
            const int index = &target == &tree ? tree.row_at(at) : list.row_at(at);
            if (index < 0) {
                return;
            }
            if (&target == &tree) {
                tree.select(index);
            }
            list.select(index);
        } else if (&target == &files || &target == &preview || &target == &reset) {
            menu_task_ = static_cast<ui::Button*>(&target);
        } else {
            return;
        }
        if (!menu.open(at, menu_task_ == nullptr ? kRowMenu : kTaskMenu, scale_)) {
            report("MENU BUSY");
        }
    }

    int scale_ = 1;
    std::string_view status_ = "SELECTED";
    ui::Button* menu_task_ = nullptr;
};

} // namespace visor::demo::desktop
