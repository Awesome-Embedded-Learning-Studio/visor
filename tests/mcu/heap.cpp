// This board gives newlib one bounded SRAM pool. Its allocator serves both
// the C++ runtime and the application's aex host bindings, even before main.
#include <aex/hosts/host_bindings.hpp>
#include <aex/memory/layout.hpp>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <malloc.h>
#include <string_view>

#include "visor/base/geometry/size.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/primitives/rectangle/rectangle.hpp"
#include "visor/ui/runtime/application.hpp"
#include "visor/ui/runtime/dirty_regions.hpp"
#include "visor/ui/widgets/button/button.hpp"
#include "visor/ui/widgets/label/label.hpp"

namespace {

alignas(std::max_align_t) constinit std::array<std::byte, 16 * 1024> arena{};
constinit std::ptrdiff_t used = 0;
constinit unsigned live = 0;

} // namespace

// The board owns the memory range; newlib handles splitting and reuse.
extern "C" void* _sbrk(std::ptrdiff_t delta) {
    if (delta < -used || delta > std::ssize(arena) - used) {
        errno = ENOMEM;
        return reinterpret_cast<void*>(-1);
    }
    auto* start = arena.data() + used;
    used += delta;
    return start;
}

namespace aex::host {

void* Allocate(memory::Layout layout) noexcept {
    if (!layout.is_valid() || layout.size == 0 || layout.size > arena.size() ||
        layout.alignment > arena.size()) {
        return nullptr;
    }
    void* ptr = ::memalign(layout.alignment, layout.size);
    if (ptr != nullptr) {
        ++live;
    }
    return ptr;
}

void Deallocate(void* ptr, memory::Layout /*layout*/) noexcept {
    if (ptr != nullptr) {
        --live;
        std::free(ptr);
    }
}

} // namespace aex::host

namespace {

using namespace visor;
using Frame = canvas::Canvas<base::SizeI{.w = 128, .h = 64}>;

// Exercise the same heap from a global constructor and again after its label is gone.
const bool booted = [] {
    const ui::Label boot({0, 0}, "BOOT");
    return boot.valid() && !boot.bounds().is_empty() && live > 0 && used > 0;
}();

// Inspect just the label rows: the button alone must not make an empty text draw pass.
bool has_ink(const Frame& frame, int top) {
    for (int y = top; y < top + 7; ++y) {
        for (int x = 0; x < 128; ++x) {
            if (frame.get({x, y})) {
                return true;
            }
        }
    }
    return false;
}

int exercise() {
    Frame frame;
    ui::DirtyRegions dirty;
    ui::Rectangle root({.pos = {0, 0}, .size = {.w = 128, .h = 64}});
    root.set_fill(canvas::ColorRole::Background);
    root.set_dirty_sink(&dirty);
    ui::Button button({.pos = {4, 32}, .size = {.w = 72, .h = 20}});
    button.set_label("SET", ui::kDefaultBitmapFont);
    ui::CanvasPainter paint{frame, root.effective_theme()};
    if (!root.add_child(&button)) {
        return 1;
    }
    {
        ui::Label owned({1, 1}, "OK");
        ui::Label fixed({1, 16}, "MONO", ui::kDefaultBitmapFont);
        if (!owned.valid() || !fixed.valid() || !root.add_child(&owned) ||
            !root.add_child(&fixed)) {
            return 2;
        }
        root.draw(paint);
        if (!has_ink(frame, 1) || !has_ink(frame, 16) || !has_ink(frame, 32)) {
            return 3;
        }

        dirty.clear();
        constexpr std::string_view text = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345"
                                          "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
        if (!owned.set_text(text) || owned.text() != text || owned.text().data() == text.data() ||
            !dirty.touches(owned.bounds()) || live != 2) {
            return 4;
        }
        // Fill the remaining heap with requests of exactly the size of the
        // next edit. The same edit must succeed after returning these blocks.
        std::array<char, 256> next{};
        next.fill('A');
        const std::string_view update{next.data(), next.size()};
        {
            std::array<base::HostBuffer<char>, arena.size() / next.size()> pressure;
            for (auto& block : pressure) {
                block = base::try_host_buffer<char>(next.size());
                if (!block) {
                    break;
                }
            }
            const auto before = owned.bounds();
            dirty.clear();
            if (!pressure.front() || pressure.back() || owned.set_text(update) ||
                owned.text() != text || owned.bounds() != before || dirty.count() != 0 ||
                !fixed.set_text(text) || fixed.text().data() != text.data()) {
                return 5;
            }
        }
        if (!owned.set_text(update) || owned.text() != update ||
            owned.text().data() == next.data()) {
            return 10;
        }
        for (int i = 0; i < 10; ++i) {
            frame.set_clear(false);
            root.draw(paint);
            if (!has_ink(frame, 1) || !has_ink(frame, 16)) {
                return 6;
            }
        }
        if (!root.remove_child(&owned) || !root.remove_child(&fixed)) {
            return 7;
        }
    }

    // Exercise the subscriber list after the inheriting label is gone.
    ui::Application::set_default_bitmap_font(ui::kDefaultBitmapFont);
    root.draw(paint);
    if (has_ink(frame, 1) || has_ink(frame, 16) || !root.remove_child(&button)) {
        return 8;
    }
    return 0;
}

} // namespace

int main() {
    if (!booted || live != 0) {
        return 100;
    }
    for (int i = 0; i < 100; ++i) {
        if (const int result = exercise()) {
            return result;
        }
        if (live != 0) {
            return 9;
        }
    }
    return 0;
}
