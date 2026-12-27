#include "testing.hpp"

#include <aex/hosts/host_bindings.hpp>
#include <aex/memory/layout.hpp>
#include <aex/memory/weak_ptr.hpp>
#include <aex/memory/weak_ptr/factory.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <string_view>

#include "visor/base/geometry/size.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/layout/text_layout.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/runtime/application.hpp"
#include "visor/ui/runtime/dirty_regions.hpp"
#include "visor/ui/widgets/label/label.hpp"

namespace {

using visor::ui::CanvasPainter;
using visor::ui::Label;
using Frame = visor::canvas::Canvas<visor::base::SizeI{.w = 100, .h = 48}>;
constexpr std::string_view kLong = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJ";

struct alignas(64) Block {
    std::array<std::byte, 2048> storage{};
    aex::memory::Layout layout;
};

struct Pool {
    std::array<Block, 3> blocks{};
    std::size_t requests = 0;
    std::size_t live = 0;
    std::size_t limit = 0;
};

Pool& pool() noexcept {
    static constinit Pool state;
    return state;
}

void refused_storage() {
    Frame frame;
    Label failed({1, 2}, "cannot allocate");
    VISOR_CHECK(!failed.valid());
    VISOR_CHECK(failed.bounds().is_empty() && failed.text().empty());
    VISOR_CHECK(!failed.set_text("retry"));
    VISOR_CHECK(!failed.set_font({}));
    failed.draw(CanvasPainter{frame});
    const auto attempts = pool().requests;
    Label fixed({0, 0}, "OK", visor::ui::kDefaultBitmapFont);
    VISOR_CHECK(fixed.valid());
    VISOR_CHECK(fixed.set_text(kLong));
    fixed.draw(CanvasPainter{frame});
    VISOR_CHECK_EQ(pool().requests, attempts);

    pool().limit = 1;
    Label large({0, 0}, kLong);
    VISOR_CHECK(!large.valid());
    visor::ui::Application::set_default_bitmap_font(visor::ui::kDefaultBitmapFont);
    VISOR_CHECK(!large.valid());
    VISOR_CHECK(large.bounds().is_empty());
    VISOR_CHECK(large.set_text("OK") && large.valid());
}

void replace_text() {
    auto& state = pool();
    state.limit = 1;
    visor::ui::DirtyRegions dirty;
    Label label({0, 0}, "OK");
    VISOR_CHECK(label.valid());
    label.set_dirty_sink(&dirty);
    dirty.clear();
    const auto initial = label.bounds();
    VISOR_CHECK(!label.set_text(kLong));
    VISOR_CHECK_EQ(label.text(), "OK");
    VISOR_CHECK_EQ(label.bounds(), initial);
    VISOR_CHECK_EQ(dirty.count(), 0U);
    state.limit = 2;
    VISOR_CHECK(label.set_text(kLong));
    VISOR_CHECK_EQ(label.text(), kLong);
    VISOR_CHECK(label.text().data() != kLong.data());
    VISOR_CHECK(dirty.touches(initial));
    VISOR_CHECK_EQ(state.live, 2U);
    const auto attempts = state.requests;
    VISOR_CHECK(label.set_text(label.text().substr(3)));
    VISOR_CHECK_EQ(label.text(), kLong.substr(3));
    Frame frame;
    label.draw(CanvasPainter{frame});
    label.draw(CanvasPainter{frame});
    VISOR_CHECK_EQ(state.requests, attempts);
    VISOR_CHECK(!label.set_text("a new text that needs an even larger allocation than before"));
    VISOR_CHECK_EQ(label.text(), kLong.substr(3));
    VISOR_CHECK(label.set_text(label.text().substr(1, 5)));
    VISOR_CHECK_EQ(label.text(), "45678");
    VISOR_CHECK_EQ(state.live, 1U);
    VISOR_CHECK(label.set_text(label.text().substr(1, 3)));
    VISOR_CHECK_EQ(label.text(), "567");
}

void weak_callback() {
    // Only an owner that actually issues a callback needs a control block.
    pool().limit = 0;
    aex::memory::WeakPtr<Label> pending;
    {
        Label target({0, 0}, "OK", visor::ui::kDefaultBitmapFont);
        aex::memory::WeakPtrFactory<Label> references{&target};
        VISOR_CHECK(!references.get_weak_ptr());
        pool().limit = 1;
        pending = references.get_weak_ptr();
        VISOR_CHECK_EQ(pending.get(), &target);
    }
    VISOR_CHECK(!pending);
}

void uncached_raster() {
    using visor::ui::FontDatabase;
    if (!FontDatabase::supports_file_loading()) {
        return;
    }
    const auto file = std::filesystem::path{__FILE__}.parent_path().parent_path() /
                      "desktop/fixtures/visor-test-latin.ttf";
    FontDatabase fonts;
    pool().limit = 0;
    VISOR_CHECK(fonts.add_file(file.string()) ==
                std::unexpected(visor::ui::FontLoadError::OutOfMemory));
    pool().limit = 1;
    VISOR_CHECK(fonts.add_file(file.string()).has_value());
    const visor::ui::TextLayout layout{fonts, {}, "A"};
    Frame direct;
    Frame cached;
    layout.draw(CanvasPainter{direct}, {3, 3}, visor::canvas::ColorRole::Foreground);
    VISOR_CHECK_EQ(fonts.cached_glyph_bytes(), 0U);
    pool().limit = 2;
    layout.draw(CanvasPainter{cached}, {3, 3}, visor::canvas::ColorRole::Foreground);
    VISOR_CHECK(fonts.cached_glyph_bytes() != 0);
    VISOR_CHECK(std::ranges::any_of(direct.pixels(), [](auto byte) { return byte != 0; }));
    VISOR_CHECK(std::ranges::equal(cached.pixels(), direct.pixels()));
}

} // namespace

namespace aex::host {

void* Allocate(memory::Layout layout) noexcept {
    auto& state = pool();
    ++state.requests;
    if (state.live >= state.limit || !layout.is_valid() || layout.size == 0 ||
        layout.size > state.blocks.front().storage.size() || layout.alignment > alignof(Block)) {
        return nullptr;
    }
    for (auto& block : state.blocks) {
        if (block.layout.size == 0) {
            block.layout = layout;
            ++state.live;
            return block.storage.data();
        }
    }
    return nullptr;
}

// NOLINTNEXTLINE(misc-const-correctness) -- host binding signature.
void Deallocate(void* ptr, memory::Layout layout) noexcept {
    if (ptr == nullptr) {
        return;
    }
    for (auto& block : pool().blocks) {
        if (block.storage.data() == ptr) {
            VISOR_CHECK_EQ(block.layout, layout);
            block.layout = {};
            --pool().live;
            return;
        }
    }
    VISOR_CHECK(false && "storage did not come from this host");
}

} // namespace aex::host

int main() {
    refused_storage();
    VISOR_CHECK_EQ(pool().live, 0U);
    replace_text();
    VISOR_CHECK_EQ(pool().live, 0U);
    weak_callback();
    VISOR_CHECK_EQ(pool().live, 0U);
    uncached_raster();
    VISOR_CHECK_EQ(pool().live, 0U);
    return visor::testing::failure_count() == 0 ? 0 : 1;
}
