// A monochrome control gallery rendered entirely by the portable UI core.

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/bindings/display.hpp"
#ifdef VISOR_GALLERY_WIN32
#    include "visor/bindings/win32/win32_window_host.hpp"
#else
#    include "visor/bindings/x11/x11_window_host.hpp"
#endif
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/canvas/pixel_convert.hpp"
#include "visor/canvas/pixel_traits.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/font/text.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/runtime/dirty_regions.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/runtime/run_loop.hpp"
#include "visor/ui/style/control_style.hpp"
#include "visor/ui/style/theme.hpp"
#include "visor/ui/widgets/button/button.hpp"
#include "visor/ui/widgets/checkbox/checkbox.hpp"
#include "visor/ui/widgets/dropdown/dropdown.hpp"
#include "visor/ui/widgets/radio/radio.hpp"
#include "visor/ui/widgets/slider/slider.hpp"
#include "visor/ui/widgets/textbox/textbox.hpp"
#include "visor/ui/widgets/widget.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <print>
#include <string_view>
#include <thread>
#include <utility>

namespace {
using visor::base::PointI;
using visor::base::RectI;
using visor::base::SizeI;
using visor::canvas::ColorRole;
using visor::canvas::Ink;
using visor::ui::kDefaultBitmapFont;
constexpr SizeI kScreen{.w = 480, .h = 320};
constexpr RectI kScreenBounds{.pos = {0, 0}, .size = kScreen};
constexpr visor::ui::Theme kPaper{
    .background = Ink::white(),
    .foreground = Ink::black(),
    .muted = Ink::black(),
    .accent = Ink::black(),
    .on_accent = Ink::white(),
    .border = Ink::black(),
    .disabled = Ink::black(),
    .corner_radius = {.top_left = 3, .top_right = 3, .bottom_right = 3, .bottom_left = 3},
};
constexpr visor::ui::Theme kNight{
    .background = Ink::black(),
    .foreground = Ink::white(),
    .muted = Ink::white(),
    .accent = Ink::white(),
    .on_accent = Ink::black(),
    .border = Ink::white(),
    .disabled = Ink::white(),
    .corner_radius = {.top_left = 3, .top_right = 3, .bottom_right = 3, .bottom_left = 3},
};

class Gallery final : public visor::ui::Widget {
  public:
    Gallery() : Widget{kScreenBounds} {
        set_theme(&kPaper);
        name_.set_text("VISOR-01");
        brightness_.set_value(brightness_.max() * 65 / 100);
        apply_.set_label("APPLY", kDefaultBitmapFont);
        reset_.set_label("RESET", kDefaultBitmapFont);
        reset_.set_outlined(true);
    }

    [[nodiscard]] bool initialize() noexcept {
        if (!appearance_.add_option("PAPER") || !appearance_.add_option("NIGHT") ||
            !output_.add_option("MONO / 1 BIT") || !output_.add_option("OLED / I2C") ||
            !output_.add_option("PC / X11")) {
            return false;
        }
        appearance_.select(0);
        output_.select(0);
        appearance_.set_on_change(
            [](visor::ui::RadioGroup& group, void* context) {
                auto& gallery = *static_cast<Gallery*>(context);
                gallery.set_theme(group.selected() == 0 ? &kPaper : &kNight);
            },
            this);
        apply_.set_on_activate(
            [](visor::ui::Button&, void* context) {
                auto& gallery = *static_cast<Gallery*>(context);
                gallery.status_ = "SETTINGS APPLIED.";
                gallery.invalidate(kScreenBounds);
            },
            this);
        reset_.set_on_activate(
            [](visor::ui::Button&, void* context) {
                auto& gallery = *static_cast<Gallery*>(context);
                gallery.name_.set_text("VISOR-01");
                gallery.grid_.set_checked(false);
                gallery.brightness_.set_value(gallery.brightness_.max() * 65 / 100);
                gallery.appearance_.select(0);
                gallery.output_.select(0);
                gallery.output_.set_open(false);
                gallery.status_ = "DEFAULTS RESTORED.";
                gallery.invalidate(kScreenBounds);
            },
            this);
        brightness_.set_on_value(
            [](visor::ui::Slider&, void* context) {
                static_cast<Gallery*>(context)->invalidate(kScreenBounds);
            },
            this);
        // The list is last so its expanded rows paint above the card content.
        return add_child(&name_) && add_child(&grid_) && add_child(&brightness_) &&
               add_child(&appearance_) && add_child(&reset_) && add_child(&apply_) &&
               add_child(&output_);
    }

  protected:
    void on_draw(const visor::ui::Painter& painter) const noexcept override {
        const auto fg = ColorRole::Foreground;
        const auto bg = ColorRole::Background;
        painter.fill(bounds(), bg);
        const auto text = [&](PointI at, std::string_view words, int scale = 1) {
            visor::ui::draw_text(painter, at, kDefaultBitmapFont, words, fg, scale);
        };
        text({22, 20}, "VISOR", 3);
        text({24, 50}, "SMALL PIXELS. CLEAR INTENT.");
        text({342, 23}, "CONTROL STUDY / 01");
        text({342, 39}, "480 X 320 / 1 BPP");
        painter.fill(RectI{.pos = {22, 72}, .size = {.w = 436, .h = 1}}, fg);
        text({24, 87}, "DISPLAY SETTINGS");
        text({336, 87}, "BLACK. WHITE. DONE.");
        visor::ui::paint_outline(
            painter, {.pos = {22, 108}, .size = {.w = 278, .h = 154}}, ColorRole::Border,
            ColorRole::Background,
            {.top_left = 4, .top_right = 4, .bottom_right = 4, .bottom_left = 4});
        visor::ui::paint_outline(
            painter, {.pos = {312, 108}, .size = {.w = 146, .h = 154}}, ColorRole::Border,
            ColorRole::Background,
            {.top_left = 4, .top_right = 4, .bottom_right = 4, .bottom_left = 4});
        text({36, 121}, "DEVICE NAME");
        text({57, 181}, "ENABLE PIXEL GRID");
        text({36, 214}, "BRIGHTNESS");
        std::array<char, 8> percent{};
        const int percentage =
            ((brightness_.value() * 100) + (brightness_.max() / 2)) / brightness_.max();
        const int count = std::snprintf(percent.data(), percent.size(), "%d%%", percentage);
        if (count < 0) {
            percent[0] = '\0';
        }
        text({244, 234}, percent.data());
        text({326, 121}, "APPEARANCE");
        text({326, 197}, "OUTPUT");
        text({24, 287}, status_);
        painter.fill(RectI{.pos = {22, 310}, .size = {.w = 3, .h = 3}}, fg);
        text({32, 308}, "TAB TO EXPLORE / ARROWS TO ADJUST");
        text({380, 308}, "VISOR / 0.1");
    }

  private:
    visor::ui::TextBox name_{RectI{.pos = {36, 137}, .size = {.w = 250, .h = 23}},
                             kDefaultBitmapFont};
    visor::ui::Checkbox grid_{RectI{.pos = {34, 176}, .size = {.w = 17, .h = 17}}};
    visor::ui::Slider brightness_{RectI{.pos = {36, 229}, .size = {.w = 192, .h = 17}}};
    visor::ui::RadioGroup appearance_{RectI{.pos = {324, 137}, .size = {.w = 120, .h = 30}},
                                      kDefaultBitmapFont};
    visor::ui::Button reset_{RectI{.pos = {252, 277}, .size = {.w = 82, .h = 23}}};
    visor::ui::Button apply_{RectI{.pos = {346, 277}, .size = {.w = 112, .h = 23}}};
    visor::ui::Dropdown output_{RectI{.pos = {326, 212}, .size = {.w = 118, .h = 23}},
                                kDefaultBitmapFont};
    std::string_view status_ = "READY WHEN YOU ARE.";
};

/**
 * Runs the gallery against a window that speaks one wire format, in a canvas
 * of that same format. The scene is one tree either way: the format only
 * decides what a pixel is, so the mono window and the color window draw the
 * same controls. The canvas is the raster profile: pass a full-frame canvas
 * and every rebuild submits one region, pass a strip canvas and the same
 * run_dirty covers the screen in bands -- the desktop gets to watch the
 * small-RAM shape live.
 */
template <typename Frame>
int run_window(Gallery& panel, visor::host::PixelFormat format) {
#ifdef VISOR_GALLERY_WIN32
    visor::host::win32::Win32WindowHost host;
    if (!host.open(L"Visor Controls (Win32)", kScreen, 2, format)) {
        std::fputs("visor: cannot open a Win32 window\n", stderr);
        return 1;
    }
#else
    auto opened = visor::host::x11::X11WindowHost::open(nullptr, kScreen.w, kScreen.h, 2, format);
    if (!opened.has_value()) {
        std::println(stderr, "visor: cannot open the display (is DISPLAY set?)");
        return 1;
    }
    auto host = std::move(*opened);
#endif
    visor::ui::InputRouter input;
    visor::ui::DirtyRegions dirty;
    panel.set_dirty_sink(&dirty);
    dirty.push(kScreenBounds);
    Frame frame;
    if constexpr (Frame::kHeight < kScreen.h) {
        std::println("visor: strip raster, {} rows per band", Frame::kHeight);
    }
    std::puts("visor: Tab to navigate, arrows to adjust, Enter to activate, close with X");
    while (!host.close_requested()) {
        static_cast<void>(visor::ui::run_dirty(host.table(), panel, input, frame, kScreen, dirty));
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    return 0;
}
} // namespace

int main(int argc, char* const* argv) {
    Gallery panel;
    if (!panel.initialize()) {
        std::println(stderr, "visor: the gallery's child or option table is full");
        return 1;
    }
    using Frame = visor::canvas::Canvas<kScreen>;
    // The snapshots draw the same scene without opening a window.
    if (argc == 3 && std::strcmp(argv[1], "--snapshot") == 0) {
        Frame frame;
        panel.draw(visor::ui::CanvasPainter{frame, *panel.theme()});
        auto* file = std::fopen(argv[2], "wb");
        if (file == nullptr) {
            return 1;
        }
        std::print(file, "P4\n{} {}\n", kScreen.w, kScreen.h);
        // PBM uses 1 for black; the canvas uses 1 for a lit pixel.
        for (const auto byte : frame.pixels()) {
            const auto inverted = static_cast<unsigned char>(255 - byte);
            if (std::fwrite(&inverted, 1, 1, file) != 1) {
                static_cast<void>(std::fclose(file));
                return 1;
            }
        }
        return std::fclose(file) == 0 ? 0 : 1;
    }
    // The color snapshot uses the same gallery and RGB565 canvas as the window.
    if (argc == 3 && std::strcmp(argv[1], "--snapshot-color") == 0) {
        using ColorFrame = visor::canvas::Canvas<kScreen, visor::canvas::Rgb565Traits>;
        ColorFrame frame;
        panel.set_theme(&visor::ui::kColorTheme);
        panel.draw(visor::ui::CanvasPainter{frame, visor::ui::kColorTheme});
        auto* file = std::fopen(argv[2], "wb");
        if (file == nullptr) {
            return 1;
        }
        std::print(file, "P6\n{} {}\n255\n", kScreen.w, kScreen.h);
        bool written = true;
        for (int y = 0; y < kScreen.h && written; ++y) {
            for (int x = 0; x < kScreen.w && written; ++x) {
                const std::uint32_t wide =
                    visor::canvas::rgb565_to_xrgb8888(frame.get(visor::base::PointI{x, y}));
                // NOLINTBEGIN(bugprone-signed-bitwise): channel shifts on an
                // unsigned word; the shift counts are the plain ints the check
                // reads as signed operands.
                const std::array<unsigned char, 3> pixel{
                    static_cast<unsigned char>((wide >> 16) & 0xffU),
                    static_cast<unsigned char>((wide >> 8) & 0xffU),
                    static_cast<unsigned char>(wide & 0xffU),
                };
                // NOLINTEND(bugprone-signed-bitwise)
                written = std::fwrite(pixel.data(), 1, pixel.size(), file) == pixel.size();
            }
        }
        return (written && std::fclose(file) == 0) ? 0 : 1;
    }
    // --color: the same gallery through an RGB565 canvas and an RGB565 window,
    // with the color preset. This is the eyeball channel: one flag between the
    // mono picture and the colored one, no rebuild between them. --strip
    // composes with either picture and swaps the full-frame canvas for a
    // 64-row strip, the small-RAM raster profile at station size.
    bool color = false;
    bool strip = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--color") == 0) {
            color = true;
        } else if (std::strcmp(argv[i], "--strip") == 0) {
            strip = true;
        } else {
            std::println(stderr, "visor: unknown flag {}", argv[i]);
            return 1;
        }
    }
    using MonoStripe = visor::canvas::Canvas<SizeI{.w = kScreen.w, .h = 64}>;
    using ColorFrame = visor::canvas::Canvas<kScreen, visor::canvas::Rgb565Traits>;
    using ColorStripe =
        visor::canvas::Canvas<SizeI{.w = kScreen.w, .h = 64}, visor::canvas::Rgb565Traits>;
    if (color) {
        panel.set_theme(&visor::ui::kColorTheme);
        if (strip) {
            return run_window<ColorStripe>(panel, visor::host::PixelFormat::RGB565);
        }
        return run_window<ColorFrame>(panel, visor::host::PixelFormat::RGB565);
    }
    if (strip) {
        return run_window<MonoStripe>(panel, visor::host::PixelFormat::Mono1);
    }
    return run_window<Frame>(panel, visor::host::PixelFormat::Mono1);
}
