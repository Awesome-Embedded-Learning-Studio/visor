# Demo binaries exercising the hosts the way a reader would: build, run, look.
# Each demo lives in its own folder under a category directory (ui, base,
# platform, third_party) and is built only when the hosts it links are in
# target.hosts, so a core-only build carries no demo that cannot link.
# Binaries still land in build/examples, the path every README command uses.
set(VISOR_EXAMPLE_OUTPUT_DIR "${CMAKE_BINARY_DIR}/examples")

add_executable(primitives_gallery ui/primitives_gallery/primitives_gallery.cpp)
target_link_libraries(primitives_gallery PRIVATE visor.ui)
target_compile_definitions(primitives_gallery PRIVATE ${VISOR_STANDARD_CRT_DEFINITIONS})
add_test(NAME visor.primitives_gallery COMMAND primitives_gallery
         "${CMAKE_CURRENT_BINARY_DIR}/primitives_gallery.ppm")

add_executable(desktop_controls ui/desktop_controls/desktop_controls.cpp)
target_link_libraries(desktop_controls PRIVATE visor.ui)
if("x11" IN_LIST VISOR_HOSTS)
    target_link_libraries(desktop_controls PRIVATE visor.host.x11 visor.host)
    target_compile_definitions(desktop_controls PRIVATE VISOR_DESKTOP_X11)
elseif("win32" IN_LIST VISOR_HOSTS)
    target_link_libraries(desktop_controls PRIVATE visor.host.win32 visor.host)
    target_compile_definitions(desktop_controls PRIVATE VISOR_DESKTOP_WIN32
                                                       ${VISOR_STANDARD_CRT_DEFINITIONS})
endif()
add_test(NAME visor.desktop_controls.selftest COMMAND desktop_controls --self-test)

# Widget-carrying demos: what a screen full of controls looks like, and what
# the interactive lines (animation, a game, the popup layer) do with them.
if("x11" IN_LIST VISOR_HOSTS)
    add_executable(x11_window ui/controls_window/controls_window.cpp)
    set_target_properties(x11_window PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                                "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_link_libraries(x11_window PRIVATE visor.host.x11 visor.host visor.ui)
endif()

if("win32" IN_LIST VISOR_HOSTS)
    add_executable(win32_window ui/controls_window/controls_window.cpp)
    set_target_properties(win32_window PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                                  "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_compile_definitions(win32_window PRIVATE VISOR_GALLERY_WIN32
                                                    ${VISOR_STANDARD_CRT_DEFINITIONS})
    target_link_libraries(win32_window PRIVATE visor.host.win32 visor.ui)
endif()

if("x11" IN_LIST VISOR_HOSTS AND "offscreen" IN_LIST VISOR_HOSTS)
    add_executable(signal ui/signal/signal.cpp)
    set_target_properties(signal PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_link_libraries(signal PRIVATE visor.host.x11 visor.host.offscreen visor.host visor.ui)
    add_test(NAME visor.signal.selftest COMMAND signal --self-test)

    add_executable(snake ui/snake/snake.cpp)
    set_target_properties(snake PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_link_libraries(snake PRIVATE visor.host.x11 visor.host.offscreen visor.host visor.ui)
    add_test(NAME visor.snake.selftest COMMAND snake --self-test)

    add_executable(popup ui/popup/popup.cpp)
    set_target_properties(popup PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_link_libraries(popup PRIVATE visor.host.x11 visor.host visor.ui)
    add_test(NAME visor.popup.selftest COMMAND popup --self-test)
endif()

# Capability demos: one frame-line feature shown on its own, no widget story.
# Outline loading only exists under features.desktop_fonts, so this one lives
# behind that switch.
if("x11" IN_LIST VISOR_HOSTS AND "offscreen" IN_LIST VISOR_HOSTS AND VISOR_ENABLE_DESKTOP_FONTS)
    add_executable(font_demo base/font_demo/font_demo.cpp)
    set_target_properties(font_demo PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                               "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_link_libraries(font_demo PRIVATE visor.host.x11 visor.host.offscreen visor.host
                                            visor.ui)
    add_test(NAME visor.font_demo.selftest COMMAND font_demo --self-test
            "${CMAKE_SOURCE_DIR}/tests/desktop/fixtures/visor-test-latin.ttf")
endif()

# Platform demos and smoke lanes: the second real host's eyeball, and the
# Win32 smoke that a desktop session alone can judge.
if("wayland" IN_LIST VISOR_HOSTS)
    add_executable(wayland_window platform/wayland_window/wayland_window.cpp)
    set_target_properties(wayland_window PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                                    "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_link_libraries(wayland_window PRIVATE visor.host.wayland visor.host)
endif()

if("win32" IN_LIST VISOR_HOSTS)
    add_executable(win32_window_smoke platform/win32_window_smoke/win32_window_smoke.cpp)
    set_target_properties(win32_window_smoke PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                                        "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_compile_definitions(win32_window_smoke PRIVATE ${VISOR_STANDARD_CRT_DEFINITIONS})
    target_link_libraries(win32_window_smoke PRIVATE visor.host.win32 user32 gdi32)
    add_test(NAME visor.win32.window COMMAND win32_window_smoke)
endif()

# The image round trip: PNG in, 1bpp canvas, PNG or PBM out. Needs the vendored
# codecs, so it only exists under features.image_png, and touches no host.
if(VISOR_ENABLE_IMAGE_PNG)
    add_executable(png_roundtrip third_party/png_roundtrip/png_roundtrip.cpp)
    set_target_properties(png_roundtrip PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                                   "${VISOR_EXAMPLE_OUTPUT_DIR}")
    target_compile_definitions(png_roundtrip PRIVATE ${VISOR_STANDARD_CRT_DEFINITIONS})
    target_link_libraries(png_roundtrip PRIVATE visor.image visor.core)
    add_test(NAME visor.png_roundtrip.selftest COMMAND png_roundtrip --self-test)
endif()
