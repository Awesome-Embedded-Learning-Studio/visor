// Run without arguments for a color snapshot, or pass --window for native input.
// The file names, task buttons and menu actions all belong to the sample scene.

#include "desktop_scene.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/ui/painter/canvas_painter.hpp"

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <ios>
#include <print>
#include <string_view>

#if defined(VISOR_DESKTOP_WIN32) || defined(VISOR_DESKTOP_X11)
#    include "visor/bindings/display.hpp"
#    include "visor/ui/runtime/dirty_regions.hpp"
#    include "visor/ui/runtime/run_loop.hpp"
#    include <chrono>
#    include <thread>
#    ifdef VISOR_DESKTOP_WIN32
#        include "visor/bindings/win32/win32_window_host.hpp"
#    else
#        include "visor/bindings/x11/x11_window_host.hpp"
#    endif
#endif

namespace {

using visor::base::PointI;
using visor::demo::desktop::kScreen;
using visor::demo::desktop::Scene;
using Frame = visor::canvas::Canvas<kScreen, visor::canvas::Xrgb8888Traits>;

void show_menu(Scene& scene) {
    const auto area = scene.list.bounds();
    const PointI row{area.size.w / 2, (scene.list.row_height() * 7) / 2};
    scene.click(area.pos + row, visor::host::kPointerSecondary);
}

bool self_test(Scene& scene) {
    show_menu(scene);
    if (!scene.menu.is_open() || scene.list.selected() != 3) {
        return false;
    }
    scene.click(scene.menu.item_bounds(1).pos + PointI{2, 2});
    if (scene.menu.is_open() || !scene.dialog.is_open()) {
        return false;
    }
    scene.click(scene.dialog.confirm_bounds().pos + PointI{2, 2});
    if (scene.dialog.is_open() || scene.list.selected() != 0 || scene.tree.selected() != 0) {
        return false;
    }
    const auto* previous = scene.theme();
    scene.click(scene.theme_button.bounds().pos);
    return scene.theme() != previous;
}

bool snapshot(const Scene& scene, const char* path) {
    static Frame frame;
    scene.draw(visor::ui::CanvasPainter{frame, scene.effective_theme()});
    std::ofstream file{path, std::ios::binary};
    if (!file) {
        return false;
    }
    file << "P6\n" << kScreen.w << ' ' << kScreen.h << "\n255\n";
    const auto pixels = frame.pixels();
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        file.put(static_cast<char>(pixels[i + 2]));
        file.put(static_cast<char>(pixels[i + 1]));
        file.put(static_cast<char>(pixels[i]));
    }
    file.close();
    return !file.fail();
}

#if defined(VISOR_DESKTOP_WIN32) || defined(VISOR_DESKTOP_X11)
int window(Scene& scene) {
    constexpr auto format = visor::host::PixelFormat::XRGB8888;
#    ifdef VISOR_DESKTOP_WIN32
    visor::host::win32::Win32WindowHost host;
    if (!host.open(L"Visor / Desktop controls", kScreen, 1, format)) {
        std::println(stderr, "desktop_controls: cannot open the Win32 window");
        return 1;
    }
#    else
    auto opened = visor::host::x11::X11WindowHost::open(nullptr, kScreen.w, kScreen.h, 1, format);
    if (!opened) {
        std::println(stderr, "desktop_controls: cannot open the X11 display");
        return 1;
    }
    auto& host = *opened;
#    endif
    visor::ui::DirtyRegions dirty;
    scene.set_dirty_sink(&dirty);
    dirty.push(scene.bounds());
    visor::canvas::Canvas<{.w = kScreen.w, .h = 32}, visor::canvas::Xrgb8888Traits> strip;
    while (!host.close_requested()) {
        static_cast<void>(
            visor::ui::run_dirty(host.table(), scene, scene.input, strip, kScreen, dirty));
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    scene.set_dirty_sink(nullptr);
    return 0;
}
#endif

} // namespace

int main(int argc, char* const* argv) {
    Scene scene;
    if (!scene.initialize()) {
        std::println(stderr, "desktop_controls: cannot initialize the sample scene");
        return 1;
    }
    const std::string_view mode = argc > 1 ? argv[1] : "--snapshot";
    if (argc == 2 && mode == "--self-test") {
        const bool ok = self_test(scene);
        std::println("desktop_controls self-test: {}", ok ? "ok" : "failed");
        return ok ? 0 : 1;
    }
    if (argc == 2 && mode == "--window") {
#if defined(VISOR_DESKTOP_WIN32) || defined(VISOR_DESKTOP_X11)
        return window(scene);
#else
        std::println(stderr, "desktop_controls: --window needs an X11 or Win32 build");
        return 1;
#endif
    }
    if (argc != 1 &&
        (argc != 3 || (mode != "--snapshot" && mode != "--menu" && mode != "--dialog"))) {
        std::println(stderr, "usage: desktop_controls [--snapshot file.ppm | --menu file.ppm | "
                             "--dialog file.ppm | --window | --self-test]");
        return 1;
    }
    if (mode == "--menu") {
        show_menu(scene);
        if (!scene.menu.is_open()) {
            return 1;
        }
    } else if (mode == "--dialog") {
        scene.click(scene.reset.bounds().pos);
        if (!scene.dialog.is_open()) {
            return 1;
        }
    }
    const char* path = argc == 3 ? argv[2] : "desktop_controls.ppm";
    if (!snapshot(scene, path)) {
        std::println(stderr, "desktop_controls: cannot write {}", path);
        return 1;
    }
    std::println("desktop_controls: {} x {} -> {}", kScreen.w, kScreen.h, path);
    return 0;
}
