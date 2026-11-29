# Demo binaries exercising the hosts the way a reader would: build, run, look.
# Each demo is built only when the hosts it links are in target.hosts, so a
# core-only build carries no demo that cannot link.
if("x11" IN_LIST VISOR_HOSTS)
    add_executable(x11_window controls_window.cpp)
    target_link_libraries(x11_window PRIVATE visor.host.x11 visor.host visor.ui)
endif()

if("win32" IN_LIST VISOR_HOSTS)
    add_executable(win32_window controls_window.cpp)
    target_compile_definitions(win32_window PRIVATE VISOR_GALLERY_WIN32
        ${VISOR_STANDARD_CRT_DEFINITIONS})
    target_link_libraries(win32_window PRIVATE visor.host.win32 visor.ui)

    add_executable(win32_window_smoke win32_window_smoke.cpp)
    target_link_libraries(win32_window_smoke PRIVATE visor.host.win32 user32 gdi32)
    add_test(NAME visor.win32.window COMMAND win32_window_smoke)
endif()

# The Wayland eyeball lane: the same idea on the second real host.
if("wayland" IN_LIST VISOR_HOSTS)
    add_executable(wayland_window wayland_window.cpp)
    target_link_libraries(wayland_window PRIVATE visor.host.wayland visor.host)
endif()

if("x11" IN_LIST VISOR_HOSTS AND "offscreen" IN_LIST VISOR_HOSTS)
    # The live signal lab: the same window host, an animated scene, and a
    # headless self-test so the frame loop has a judgment of its own.
    add_executable(signal signal.cpp)
    target_link_libraries(signal PRIVATE visor.host.x11 visor.host.offscreen visor.host visor.ui)
    add_test(NAME visor.signal.selftest COMMAND signal --self-test)

    # The snake: a fixed-step simulation, a two-slot turn buffer, and a board
    # repaint per step -- the frame loop's second judgment.
    add_executable(snake snake.cpp)
    target_link_libraries(snake PRIVATE visor.host.x11 visor.host.offscreen visor.host visor.ui)
    add_test(NAME visor.snake.selftest COMMAND snake --self-test)

    # The popup layer's consumer: a dropdown whose list hangs past its card.
    add_executable(popup popup.cpp)
    target_link_libraries(popup PRIVATE visor.host.x11 visor.host visor.ui)
    add_test(NAME visor.popup.selftest COMMAND popup --self-test)
endif()

# The image round trip: PNG in, 1bpp canvas, PNG or PBM out. Needs the vendored
# codecs, so it only exists under features.image_png, and touches no host.
if(VISOR_ENABLE_IMAGE_PNG)
    add_executable(png_roundtrip png_roundtrip.cpp)
    target_compile_definitions(png_roundtrip PRIVATE ${VISOR_STANDARD_CRT_DEFINITIONS})
    target_link_libraries(png_roundtrip PRIVATE visor.image visor.core)
    add_test(NAME visor.png_roundtrip.selftest COMMAND png_roundtrip --self-test)
endif()
