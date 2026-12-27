// The font line's eyeball: the same text shown by the built-in bitmap font
// and by an outline face loaded through the Application, so a reader can
// compare both paths in one window and see labels re-measure on the switch.

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/bindings/x11/x11_window_host.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/runtime/application.hpp"
#include "visor/ui/runtime/dirty_regions.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/runtime/run_loop.hpp"
#include "visor/ui/widgets/label/label.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <print>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace {

using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::ColorRole;
using visor::ui::kDefaultBitmapFont;

constexpr SizeI kScreen{.w = 480, .h = 320};
constexpr RectI kScreenBounds{.pos = {0, 0}, .size = kScreen};
constexpr int kOutlinePixels = 22;

/** The one screen: fixed bitmap captions plus labels that follow the application font. */
class FontDemo final : public visor::ui::Widget {
  public:
    FontDemo() : Widget{kScreenBounds} {
        static_cast<void>(add_child(&bitmap_line_));
        static_cast<void>(add_child(&outline_line_));
        static_cast<void>(add_child(&mixed_line_));
    }

    /**
     * Headless judgment: the labels measure their text, the application
     * default starts on the built-in bitmap, and loading an outline file
     * moves the database-backed labels while the fixed one stays put.
     */
    [[nodiscard]] bool self_test(std::string_view font_path) noexcept {
        if (bitmap_line_.bounds().size.w == 0 || outline_line_.bounds().size.w == 0 ||
            mixed_line_.bounds().size.w == 0) {
            return false; // every label must measure its own text
        }
        const RectI bitmap_before = bitmap_line_.bounds();
        const RectI outline_before = outline_line_.bounds();

        if (!font_path.empty()) {
            const auto loaded = visor::ui::Application::add_font_file(font_path, kOutlineFamily);
            if (!loaded.has_value()) {
                return false;
            }
            const std::array fallbacks{std::string_view{kOutlineFamily}};
            visor::ui::Application::set_font_fallbacks(fallbacks);
            visor::ui::Application::set_default_font(visor::ui::Font{
                .family = std::string{kOutlineFamily},
                .pixel_size = kOutlinePixels,
            });
            if (outline_line_.bounds() == outline_before) {
                return false; // inheriting labels must re-measure on the new default
            }
        }
        return bitmap_line_.bounds() == bitmap_before;
    }

    /** The family the outline request names, valid once a file loaded under it. */
    static constexpr std::string_view kOutlineFamily = "visor-demo";

  protected:
    void on_draw(const visor::ui::Painter& painter) const noexcept override {
        painter.fill(bounds(), ColorRole::Background);
        visor::ui::draw_text(painter, {24, 16}, kDefaultBitmapFont, "VISOR // FONTS",
                             ColorRole::Foreground, 2);
        visor::ui::draw_text(painter, {24, 284}, kDefaultBitmapFont,
                             "BUILT-IN BITMAP ON TOP / APPLICATION DEFAULT BELOW", ColorRole::Muted,
                             1);
        visor::ui::draw_text(painter, {372, 284}, kDefaultBitmapFont, "VISOR / 0.1",
                             ColorRole::Muted, 1);
    }

  private:
    // The fixed bitmap line anchors the comparison; the two database lines
    // inherit the application default and move when it changes.
    visor::ui::Label bitmap_line_{
        {24, 64}, "BUILT-IN BITMAP FONT", kDefaultBitmapFont, ColorRole::Foreground, 2};
    visor::ui::Label outline_line_{{24, 128}, "Application default font"};
    visor::ui::Label mixed_line_{{24, 184}, "Visor 2.0 点阵与轮廓"};
};

} // namespace

int main(int argc, char* const* argv) {
    std::string_view font_path;
    bool self_test = false;
    std::string_view snapshot_path;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-test") == 0) {
            self_test = true;
        } else if (i + 1 < argc && std::strcmp(argv[i], "--snapshot") == 0) {
            snapshot_path = argv[++i];
        } else if (i + 1 < argc && std::strcmp(argv[i], "--load") == 0) {
            font_path = argv[++i];
        } else {
            font_path = argv[i];
        }
    }

    FontDemo demo;
    if (self_test) {
        if (!demo.self_test(font_path)) {
            std::println(stderr, "font demo self-test: failed");
            return 1;
        }
        std::println("font demo self-test: ok (label measurement, application default switch)");
        return 0;
    }

    if (!font_path.empty()) {
        const auto loaded =
            visor::ui::Application::add_font_file(font_path, FontDemo::kOutlineFamily);
        if (!loaded.has_value()) {
            std::println(stderr, "visor: cannot load the font file (is the path readable?)");
            return 1;
        }
        const std::array fallbacks{std::string_view{FontDemo::kOutlineFamily}};
        visor::ui::Application::set_font_fallbacks(fallbacks);
        visor::ui::Application::set_default_font(visor::ui::Font{
            .family = std::string{FontDemo::kOutlineFamily},
            .pixel_size = kOutlinePixels,
        });
    }

    if (!snapshot_path.empty()) {
        using Frame = visor::canvas::Canvas<kScreen>;
        Frame frame;
        demo.draw(visor::ui::CanvasPainter{frame, visor::ui::Application::theme()});
        auto* file = std::fopen(std::string{snapshot_path}.c_str(), "wb");
        if (file == nullptr) {
            return 1;
        }
        std::println(file, "P4\n{} {}", kScreen.w, kScreen.h);
        for (const auto byte : frame.pixels()) {
            const auto inverted = static_cast<unsigned char>(255 - byte);
            if (std::fwrite(&inverted, 1, 1, file) != 1) {
                static_cast<void>(std::fclose(file));
                return 1;
            }
        }
        return std::fclose(file) == 0 ? 0 : 1;
    }

    auto opened = visor::host::x11::X11WindowHost::open(nullptr, kScreen.w, kScreen.h, 2);
    if (!opened.has_value()) {
        std::println(stderr, "visor: cannot open the display (is DISPLAY set?)");
        return 1;
    }
    auto host = std::move(*opened);
    visor::ui::InputRouter input;
    visor::ui::DirtyRegions dirty;
    demo.set_dirty_sink(&dirty);
    dirty.push(kScreenBounds);
    using Frame = visor::canvas::Canvas<kScreen>;
    Frame frame;
    std::println("visor: pass a font file as the only argument to see the outline face");
    while (!host.close_requested()) {
        static_cast<void>(visor::ui::run_dirty(host.table(), demo, input, frame, kScreen, dirty));
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    return 0;
}
