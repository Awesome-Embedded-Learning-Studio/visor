#include "testing.hpp"

#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/canvas/canvas.hpp"
#include "visor/ui/font/default_bitmap_font.hpp"
#include "visor/ui/painter/canvas_painter.hpp"
#include "visor/ui/primitives/rectangle/rectangle.hpp"
#include "visor/ui/runtime/input_router.hpp"
#include "visor/ui/widgets/textbox/textbox.hpp"

#include <cstdint>
#include <string>

namespace {

using visor::base::RectI;
using visor::host::KeyDown;
using visor::host::KeyUp;
using visor::host::kKeyBackspace;
using visor::host::kKeyEnter;
using visor::host::kKeyEscape;
using visor::host::kKeyLeft;
using visor::host::kKeyTab;
using visor::ui::dispatch_event;
using visor::ui::InputRouter;
using visor::ui::kDefaultBitmapFont;
using visor::ui::kTextBoxCapacity;
using visor::ui::TextBox;

constexpr RectI kBounds{.pos = {}, .size = {.w = 26, .h = 26}};

void count_event([[maybe_unused]] TextBox& editor, void* context) {
    ++*static_cast<int*>(context);
}

struct Editor {
    TextBox::PathBuffer checkpoint{};
    TextBox box{kBounds, kDefaultBitmapFont, checkpoint};
    InputRouter input;
    int edits = 0;
    int submits = 0;

    Editor() {
        box.set_focused(true);
        box.set_on_change(count_event, &edits);
        box.set_on_submit(count_event, &submits);
    }

    void down(std::uint32_t code) { dispatch_event(box, input, KeyDown{.code = code}, 0, false); }
    void up(std::uint32_t code) { dispatch_event(box, input, KeyUp{.code = code}, 0, false); }
};

void rolls_back_to_the_latest_checkpoint() {
    Editor editor;
    VISOR_CHECK(editor.box.set_text("/usr"));
    editor.down('a');
    editor.down(kKeyEscape);
    editor.up(kKeyEscape);
    VISOR_CHECK_EQ(editor.box.text(), "/usr");
    VISOR_CHECK_EQ(editor.edits, 3);
    VISOR_CHECK_EQ(editor.submits, 0);
    editor.down('/');
    editor.down(kKeyEnter);
    editor.down(kKeyEnter);
    editor.up('/');
    editor.down(kKeyEnter);
    VISOR_CHECK_EQ(editor.submits, 1);
    VISOR_CHECK_EQ(editor.edits, 4);
    editor.up(kKeyEnter);
    editor.down(kKeyLeft);
    editor.down(kKeyBackspace);
    VISOR_CHECK_EQ(editor.box.text(), "/us/");
    editor.down(kKeyEscape);
    editor.up(kKeyEscape);
    VISOR_CHECK_EQ(editor.box.text(), "/usr/");

    // An application may acknowledge an edit by setting the same value.
    editor.down('z');
    const int edits = editor.edits;
    VISOR_CHECK(editor.box.set_text(editor.box.text()));
    VISOR_CHECK_EQ(editor.edits, edits);
    editor.down('/');
    editor.down(kKeyEscape);
    VISOR_CHECK_EQ(editor.box.text(), "/usr/z");
    VISOR_CHECK_EQ(editor.submits, 1);
}

void rejects_incomplete_paths() {
    Editor editor;
    VISOR_CHECK(editor.box.set_text("/"));
    editor.down('a');
    const std::string too_long(kTextBoxCapacity + 1, 'x');
    VISOR_CHECK(!editor.box.set_text(too_long));
    VISOR_CHECK_EQ(editor.box.text(), "/a");
    VISOR_CHECK_EQ(editor.edits, 2);

    // A full draft is valid, but accepting its prefix after a dropped key is not.
    for (auto i = editor.box.text().size(); i < kTextBoxCapacity; ++i) {
        editor.down('x');
    }
    VISOR_CHECK(!editor.box.overflowed());
    editor.down('x');
    VISOR_CHECK(editor.box.overflowed());
    editor.down(kKeyEnter);
    editor.up(kKeyEnter);
    VISOR_CHECK_EQ(editor.submits, 0);
    editor.down(kKeyEscape);
    editor.up(kKeyEscape);
    VISOR_CHECK_EQ(editor.box.text(), "/");
    VISOR_CHECK(!editor.box.overflowed());

    const std::string exact(kTextBoxCapacity, 'y');
    VISOR_CHECK(editor.box.set_text(exact));
    editor.down(kKeyEnter);
    editor.up(kKeyEnter);
    VISOR_CHECK_EQ(editor.submits, 1);
    editor.down('z');
    editor.down(kKeyBackspace);
    VISOR_CHECK(!editor.box.overflowed());
    editor.down(kKeyEscape);
    VISOR_CHECK_EQ(editor.box.text(), exact);
}

void release_after_focus_change_rearms_enter() {
    Editor editor;
    TextBox next{kBounds, kDefaultBitmapFont};
    next.set_on_submit(count_event, &editor.submits);
    visor::ui::Rectangle root{kBounds};
    VISOR_CHECK(root.add_child(&editor.box));
    VISOR_CHECK(root.add_child(&next));
    const auto down = [&](std::uint32_t code) {
        dispatch_event(root, editor.input, KeyDown{.code = code}, 0, false);
    };
    down(kKeyEnter);
    down(kKeyTab);
    VISOR_CHECK(next.focused());
    down(kKeyEnter);
    VISOR_CHECK_EQ(editor.submits, 1);
    dispatch_event(root, editor.input, KeyUp{.code = kKeyEnter}, 0, false);
    down(kKeyTab);
    VISOR_CHECK(editor.box.focused());
    down(kKeyEnter);
    VISOR_CHECK_EQ(editor.submits, 2);
}

void direct_delivery_keeps_one_submission_and_callback_replacement() {
    Editor editor;
    VISOR_CHECK(editor.box.set_text("/tmp/.."));
    editor.box.set_on_submit(
        [](TextBox& box, void* data) {
            count_event(box, data);
            VISOR_CHECK(box.set_text("/"));
        },
        &editor.submits);
    editor.box.on_key_down(kKeyEnter, {});
    editor.box.on_key_up(kKeyLeft, {});
    editor.box.on_key_down(kKeyEnter, {});
    VISOR_CHECK_EQ(editor.submits, 1);
    editor.box.on_key_up(kKeyEnter, {});
    editor.down('x');
    editor.down(kKeyEscape);
    VISOR_CHECK_EQ(editor.box.text(), "/");
    editor.box.on_key_down(kKeyEnter, {});
    VISOR_CHECK_EQ(editor.submits, 2);
}

void resizing_refits_the_scaled_caret() {
    Editor editor;
    constexpr RectI wide{.pos = {}, .size = {.w = 80, .h = 26}};
    visor::canvas::Canvas<wide.size> frame;
    const visor::ui::CanvasPainter painter{frame};
    VISOR_CHECK(editor.box.set_text("ABC"));
    editor.box.set_scale(2);
    editor.box.draw(painter);
    // One 12-pixel advance fits, ending at 6 + 12. The caret is two pixels wide.
    VISOR_CHECK(frame.get({18, 12}));
    VISOR_CHECK(frame.get({19, 12}));
    VISOR_CHECK(!frame.get({20, 12}));
    editor.box.set_bounds(wide);
    editor.box.draw(painter);
    VISOR_CHECK(frame.get({42, 12}));
    VISOR_CHECK(frame.get({43, 12}));
    editor.box.set_scale(1);
    editor.box.draw(painter);
    VISOR_CHECK(frame.get({21, 12}));
    VISOR_CHECK(!frame.get({22, 12}));
    VISOR_CHECK_EQ(editor.box.text(), "ABC");
    VISOR_CHECK_EQ(editor.edits, 1);
}

} // namespace

// NOLINTNEXTLINE(misc-use-internal-linkage) -- registry entry, called from main.cpp.
void run_path_edit_tests() {
    rolls_back_to_the_latest_checkpoint();
    rejects_incomplete_paths();
    release_after_focus_change_rearms_enter();
    direct_delivery_keeps_one_submission_and_callback_replacement();
    resizing_refits_the_scaled_caret();
}
