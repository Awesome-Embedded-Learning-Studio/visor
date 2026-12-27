# Core cases link into visor.tests. The desktop font tests have their own optional target.
# The private include path lets each group reuse cases.hpp and testing.hpp.
add_executable(visor.tests
    main.cpp
    base/bit_tests.cpp
    base/host_ptr_tests.cpp
    base/id_session_tests.cpp
    base/point_tests.cpp
    base/rect_tests.cpp
    base/ring_queue_tests.cpp
    base/utf8_tests.cpp
    bindings/cinux_tests.cpp
    bindings/evdev_tests.cpp
    bindings/host_tests.cpp
    bindings/spawn_tests.cpp
    bindings/ssd1306_tests.cpp
    bindings/submit_plan_tests.cpp
    bindings/wayland_host_tests.cpp
    bindings/wayland_tests.cpp
    bindings/x11_host_tests.cpp
    bindings/x11_tests.cpp
    rendering/bitmap_tests.cpp
    rendering/canvas_tests.cpp
    rendering/clip_tests.cpp
    rendering/diff_tests.cpp
    rendering/font_tests.cpp
    rendering/pen_tests.cpp
    rendering/pixel_tests.cpp
    rendering/render_tests.cpp
    rendering/shape_tests.cpp
    toolchain/cross_tests.cpp
    toolchain/smoke_tests.cpp
    ui/choice_tests.cpp
    ui/control_tests.cpp
    ui/desktop_tests.cpp
    ui/dialog_tests.cpp
    ui/double_click_tests.cpp
    ui/event_tests.cpp
    ui/gesture_tests.cpp
    ui/layout_tests.cpp
    ui/path_edit_tests.cpp
    ui/popup_tests.cpp
    ui/primitive_tests.cpp
    ui/run_loop_tests.cpp
    ui/text_tests.cpp
    ui/theme_tests.cpp
    ui/view_tests.cpp
    ui/widget_tests.cpp)
target_include_directories(visor.tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(visor.tests PRIVATE visor.host.offscreen visor.host.cinux visor.host.evdev
                                         visor.host.posix visor.host.wayland visor.host.x11 visor.ui)

add_test(NAME visor.tests COMMAND visor.tests)

# This executable provides a bounded test host instead of the desktop binding.
add_executable(visor.memory_tests ui/host_memory_tests.cpp)
target_include_directories(visor.memory_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(visor.memory_tests PRIVATE visor.ui)
add_test(NAME visor.memory_tests COMMAND visor.memory_tests)

if(VISOR_ENABLE_DESKTOP_FONTS)
    add_executable(visor.desktop_font_tests desktop/desktop_font_tests.cpp)
    target_include_directories(visor.desktop_font_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(visor.desktop_font_tests PRIVATE visor.ui)
    add_test(NAME visor.desktop_font_tests COMMAND visor.desktop_font_tests)
endif()
