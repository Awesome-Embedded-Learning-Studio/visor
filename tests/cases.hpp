/**
 * @file cases.hpp
 * @brief Registry of desktop test-suite entry points called from main.cpp.
 */

#pragma once

// Registry of test entry points. Add one declaration per new test file, main.cpp calls each in
// turn.
/** @brief Runs the mono bitmap tests: a fontgen-shaped asset drawn via the canvas painter. */
void run_bitmap_tests();
/** @brief Runs the base bit-vocabulary tests over Bitmap, BitMask, BitRange and WordMask. */
void run_bit_tests();
/** @brief Runs the canvas tests: pixel writes and reads over the packed row layout. */
void run_canvas_tests();
/** @brief Runs nested local clipping and translation tests. */
void run_clip_tests();
/** @brief Runs the Cinux binding tests: mono-to-XRGB8888 frame expansion and event decoding. */
void run_cinux_tests();
/** @brief Runs the cross-compilation tests: the probe built by each known cross toolchain. */
void run_cross_tests();
/** @brief Runs the choice-list tests: radio selection, arrow walking and change events. */
void run_choice_tests();
/** @brief Runs the control tests: the label that measures itself from its font. */
void run_control_tests();
/** @brief Checks desktop layouts and replay in monochrome and color. */
void run_desktop_tests();
/** @brief Checks popup menus, modal focus, and confirmation. */
void run_dialog_tests();
/** @brief Runs the diff tests: areas a change owes repaint, judged by pure containment. */
void run_diff_tests();
/** @brief Runs the double-click tests: the pairing window, slop and the single-click path. */
void run_double_click_tests();
/** @brief Runs the evdev wire tests: keys and modifiers decoded into the event words. */
void run_evdev_tests();
/** @brief Runs the event-delivery tests: press ownership, wheel routing and focus targets. */
void run_event_tests();
/** @brief Runs the font tests: glyph metrics and multi-byte names drawn as canvas text. */
void run_font_tests();
/** @brief Runs the gesture tests: capture, move delivery and cancelled clicks. */
void run_gesture_tests();
/** @brief Checks desktop binding alignment, ownership transfer and destruction. */
void run_host_ptr_tests();
/** @brief Runs the host-contract tests: stride-honoring frame handover and PBM round trips. */
void run_host_tests();
/** @brief Runs the id-session tests: ID progression delegated to the caller's policy. */
void run_id_session_tests();
/** @brief Runs the layout tests: HBox and VBox geometry, spacing and owed repaints. */
void run_layout_tests();
/** @brief Checks path submission, capacity and rollback. */
void run_path_edit_tests();
/** @brief Runs the pen tests: single-pixel plots, half-open fills and out-of-bounds silence. */
void run_pen_tests();
/** @brief Runs the pixel tests: traits and conversion between canvas words and host pixels. */
void run_pixel_tests();
/** @brief Runs the point tests: arithmetic, scaling and the "(x, y)" formatter. */
void run_point_tests();
/** @brief Runs the popup tests: adoption, raise over siblings and the full-screen hit surface. */
void run_popup_tests();
/** @brief Runs the image, separator and rectangle tests. */
void run_primitive_tests();
/** @brief Runs the rect tests: emptiness, containment and the geometry helpers. */
void run_rect_tests();
/** @brief Runs the render tests: strip replay rebuilds every strip a boundary hole crosses. */
void run_render_tests();
/** @brief Checks integer geometry and replay against all three raster formats. */
void run_shape_tests();
/** @brief Runs the ring-queue tests: FIFO order and behavior at full capacity. */
void run_ring_queue_tests();
/** @brief Runs the run-loop tests: event pumping, consumption and the frame after dispatch. */
void run_run_loop_tests();
/** @brief Runs the smoke test: one check proving the harness itself wires up. */
void run_smoke_tests();
/** @brief Runs the spawn tests: child processes, their piped answers and exit words. */
void run_spawn_tests();
/** @brief Runs the text-editor tests: caret typing, backspace and submit through the stack. */
void run_text_tests();
/** @brief Runs the theme tests: rounded and per-corner fills against zone tables. */
void run_theme_tests();
/** @brief Runs the SSD1306 tests: canvas rows translated into the panel's page packing. */
void run_ssd1306_tests();
/** @brief Runs the submit-plan tests: clipped pushes and merged bands under full coverage. */
void run_submit_plan_tests();
/** @brief Runs the UTF-8 tests: decode_utf8_next over valid and malformed input. */
void run_utf8_tests();
/** @brief Checks virtualized lists, trees, and scrolling. */
void run_view_tests();
/** @brief Runs the widget tests: tree ownership, z-order, hit testing and owed repaints. */
void run_widget_tests();
/** @brief Runs the Wayland host tests against a private headless weston instance. */
void run_wayland_host_tests();
/** @brief Runs the Wayland key-repeat tests: delay, rate and stall catch-up behavior. */
void run_wayland_tests();
/** @brief Runs the X11 host tests against a private Xvfb, comparing read-back pixels. */
void run_x11_host_tests();
/** @brief Runs the X11 tests: keycodes and state masks mapped into the event words. */
void run_x11_tests();
