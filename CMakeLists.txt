cmake_minimum_required(VERSION 3.28)
project(visor LANGUAGES C CXX VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# C++20 modules are unused, disable module dependency scanning so compile_commands.json
# carries no GCC-only flags and clang-tidy/clangd parse it cleanly.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(VISOR_SANITIZE "ASan+UBSan 开关" OFF)
option(VISOR_TSAN "TSan 开关" OFF)

# The build is described by TOML, not by a wall of -D flags: config/base.toml
# carries every default, config/profiles/<name>.toml a named build, and the
# gitignored visor.local.toml a personal override. cmake/VisorConfig.cmake owns
# the three cache entries, merges the layers, validates every key against the
# schema, and prints what it decided. VISOR_PROFILE empty means base only.
# PROJECT_SOURCE_DIR rather than CMAKE_SOURCE_DIR throughout: visor must also
# configure as a subdirectory, where CMAKE_SOURCE_DIR is the parent's root.
include("${PROJECT_SOURCE_DIR}/cmake/VisorConfig.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/CompilerOptions.cmake")

# Optional developer tooling. Each check target is created only when its tool is
# present, so a plain configure, build and test run never requires them. No version
# pinning: a tool's version decides its own output, drift across versions is accepted.
find_program(VISOR_CLANG_FORMAT NAMES clang-format)
find_program(VISOR_CLANG_TIDY NAMES clang-tidy)
find_program(VISOR_DOXYGEN NAMES doxygen)

# Use the recorded v0.1.0 tree, not a package version (the tag reports 0.2.0).
# A parent embedding both projects may have added the targets already.
if(NOT TARGET aex::core)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/third_party/base/aex/include/aex/memory/allocator.hpp")
        message(FATAL_ERROR "visor: 缺少 aex，请运行 git submodule update --init -- third_party/base/aex")
    endif()
    set(AEX_BUILD_HOST ON)
    set(AEX_BUILD_TESTS OFF)
    set(AEX_BUILD_EXAMPLES OFF)
    set(AEX_INSTALL OFF)
    add_subdirectory(third_party/base/aex EXCLUDE_FROM_ALL SYSTEM)
endif()
if(NOT TARGET aex::host)
    message(FATAL_ERROR "visor: 需要 aex::host，请为 aex 启用 AEX_BUILD_HOST")
endif()

# GUI core: platform-independent header-only library. Everything public lives under
# include/visor and consumers include "visor/...". src/bindings carries one directory
# per host (B4 principle): the contract pieces sit at the top, each host
# implementation below its own leaf. The ui layer stays flat in src/ui.
add_library(visor.core INTERFACE)
target_link_libraries(visor.core INTERFACE aex::core)
target_include_directories(visor.core INTERFACE ${PROJECT_SOURCE_DIR}/include
                                               ${CMAKE_BINARY_DIR}/generated)
# Each default binding is a separate archive member. The linker only pulls it
# in when the application has not provided that binding in its own sources.
add_library(visor.host STATIC src/bindings/host.cpp src/memory/host_allocator.cpp
                              src/memory/assertion.cpp)
set_source_files_properties(src/memory/host_allocator.cpp src/memory/assertion.cpp
                            PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
target_link_libraries(visor.host PUBLIC visor.core aex::host)
if("offscreen" IN_LIST VISOR_HOSTS)
    add_library(visor.host.offscreen STATIC src/bindings/offscreen/offscreen_host.cpp)
    target_link_libraries(visor.host.offscreen PUBLIC visor.host)
endif()
# The fourth slot's POSIX filling: fork, gifts, whitelist, execve. A library
# of its own because the birth words are OS words -- the offscreen and fake
# hosts stay OS-free and simply leave the slot unwired, and the adapters
# that raise real programs link this in.
if(UNIX AND "posix" IN_LIST VISOR_HOSTS)
    add_library(visor.host.posix STATIC src/bindings/posix/spawn.cpp)
    target_link_libraries(visor.host.posix PUBLIC visor.core)
endif()

if("win32" IN_LIST VISOR_HOSTS)
    if(NOT WIN32)
        message(FATAL_ERROR "visor: win32 宿主需要 Windows 目标工具链")
    endif()
    add_library(visor.host.win32 STATIC src/bindings/win32/win32_window_host.cpp)
    target_link_libraries(visor.host.win32 PUBLIC visor.host PRIVATE user32 gdi32)
endif()
# The Cinux binding's pure half: frame expansion and event translation, free
# of mmap and ioctl so PC judgments drive them. The adapter that reads
# /dev/fb0 and /dev/event0 lives in the CinuxOS tree and links this in.
if("cinux" IN_LIST VISOR_HOSTS)
    add_library(visor.host.cinux STATIC src/bindings/cinux/frame_expand.cpp
                                        src/bindings/cinux/event_wire.cpp)
    target_link_libraries(visor.host.cinux PUBLIC visor.core)
endif()
# The evdev binding's pure half: Linux input words to core events, no
# /dev/input open or ioctl. The adapter that reads the device and clocks
# the host links this in.
if("evdev" IN_LIST VISOR_HOSTS)
    add_library(visor.host.evdev STATIC src/bindings/evdev/event_wire.cpp)
    target_link_libraries(visor.host.evdev PUBLIC visor.core)
endif()
# The X11 binding's pure half: keysym and pointer-word translation, free of
# XOpenDisplay so PC judgments drive it without a display. The window half --
# XOpenDisplay, the expose-driven repaint, the Xvfb judgments -- links the
# system Xlib (a system library, not a third-party dependency, the stage
# file's own words).
if("x11" IN_LIST VISOR_HOSTS)
    add_library(visor.host.x11 STATIC src/bindings/x11/event_wire.cpp
                                        src/bindings/x11/x11_window_host.cpp)
    find_package(X11 REQUIRED)
    target_link_libraries(visor.host.x11 PUBLIC visor.core X11::X11)
endif()
# The Wayland binding: the window half speaks the client protocol through the
# system libwayland (a system library, the X11 tier's own stance), and the
# xdg-shell half is generated from the system's protocol XML by the system's
# wayland-scanner -- nothing is vendored, the same line the X11 tier drew.
if("wayland" IN_LIST VISOR_HOSTS)
    find_package(PkgConfig REQUIRED)
    # The listener tables name the pointer's warp member, which only a 1.26-era
    # libwayland knows; older headers fail at compile time, so the floor is said
    # here instead.
    pkg_check_modules(VISOR_WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client>=1.26)
    pkg_check_modules(VISOR_WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
    pkg_get_variable(VISOR_WAYLAND_PROTOCOLS_DATADIR wayland-protocols pkgdatadir)
    # Some distributions keep wayland-scanner beside libwayland in sbin, which
    # find_program does not search by default, so the package prefix hints it.
    find_program(VISOR_WAYLAND_SCANNER NAMES wayland-scanner REQUIRED
                 HINTS "${VISOR_WAYLAND_CLIENT_PREFIX}/bin" "${VISOR_WAYLAND_CLIENT_PREFIX}/../sbin"
                       "${VISOR_WAYLAND_CLIENT_PREFIX}/sbin")
    set(VISOR_WAYLAND_GEN ${CMAKE_CURRENT_BINARY_DIR}/generated/wayland)
    add_custom_command(
        OUTPUT ${VISOR_WAYLAND_GEN}/xdg-shell-protocol.c
               ${VISOR_WAYLAND_GEN}/xdg-shell-client-protocol.h
        COMMAND ${CMAKE_COMMAND} -E make_directory ${VISOR_WAYLAND_GEN}
        COMMAND ${VISOR_WAYLAND_SCANNER} client-header
                ${VISOR_WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml
                ${VISOR_WAYLAND_GEN}/xdg-shell-client-protocol.h
        COMMAND ${VISOR_WAYLAND_SCANNER} private-code
                ${VISOR_WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml
                ${VISOR_WAYLAND_GEN}/xdg-shell-protocol.c
        DEPENDS ${VISOR_WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml
        COMMENT "wayland-scanner 生成 xdg-shell 客户端代码"
        VERBATIM)
    set_source_files_properties(${VISOR_WAYLAND_GEN}/xdg-shell-protocol.c PROPERTIES LANGUAGE C)
    add_library(visor.host.wayland STATIC src/bindings/wayland/event_wire.cpp
                                          src/bindings/wayland/key_repeat.cpp
                                          src/bindings/wayland/wayland_window_host.cpp
                                          ${VISOR_WAYLAND_GEN}/xdg-shell-protocol.c)
    # The scanner's output is a generated guest, not house code: a SYSTEM include
    # keeps clang-tidy and clang-format from reading it as visor's own.
    target_include_directories(visor.host.wayland SYSTEM PRIVATE ${VISOR_WAYLAND_GEN})
    target_compile_definitions(visor.host.wayland PRIVATE _GNU_SOURCE) # memfd_create
    target_link_libraries(visor.host.wayland PUBLIC visor.core PRIVATE PkgConfig::VISOR_WAYLAND_CLIENT)
endif()
add_library(
    visor.ui STATIC
    src/ui/font/font_database.cpp
    src/ui/font/text.cpp
    src/ui/layout/text_layout.cpp
    src/ui/painter/painter.cpp
    src/ui/painter/clipped_painter.cpp
    src/ui/primitives/image/image.cpp
    src/ui/primitives/rectangle/rectangle.cpp
    src/ui/primitives/separator/separator.cpp
    src/ui/runtime/application.cpp
    src/ui/runtime/dirty_regions.cpp
    src/ui/runtime/input_router.cpp
    src/ui/shapes/shapes.cpp
    src/ui/widgets/base/text/text_content.cpp
    src/ui/widgets/box/box.cpp
    src/ui/widgets/button/button.cpp
    src/ui/widgets/checkbox/checkbox.cpp
    src/ui/widgets/confirm_dialog/confirm_dialog.cpp
    src/ui/widgets/context_menu/context_menu.cpp
    src/ui/widgets/dropdown/dropdown.cpp
    src/ui/widgets/knob/knob.cpp
    src/ui/widgets/label/label.cpp
    src/ui/widgets/list_view/list_view.cpp
    src/ui/widgets/popup_layer/popup_layer.cpp
    src/ui/widgets/radio/radio.cpp
    src/ui/widgets/scroll_view/scroll_view.cpp
    src/ui/widgets/slider/slider.cpp
    src/ui/widgets/textbox/textbox.cpp
    src/ui/widgets/tree_view/tree_view.cpp
    src/ui/widgets/widget.cpp)
target_link_libraries(visor.ui PUBLIC visor.host)

if(VISOR_ENABLE_DESKTOP_FONTS)
    find_package(Freetype REQUIRED)
    target_sources(visor.ui PRIVATE src/ui/font/font_database_freetype.cpp
                                    src/ui/layout/text_layout_freetype.cpp)
    target_link_libraries(visor.ui PRIVATE Freetype::Freetype)
else()
    target_sources(visor.ui PRIVATE src/ui/font/font_database_stub.cpp
                                    src/ui/layout/text_layout_stub.cpp)
endif()

# Only the optional codecs need the zlib and libpng submodules.
if(VISOR_ENABLE_IMAGE_PNG)
    add_subdirectory(third_party)
endif()

file(GLOB_RECURSE VISOR_FORMAT_SOURCES CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/include/*.hpp
    ${PROJECT_SOURCE_DIR}/src/*.hpp
    ${PROJECT_SOURCE_DIR}/src/*.cpp
    ${PROJECT_SOURCE_DIR}/examples/*.hpp
    ${PROJECT_SOURCE_DIR}/examples/*.cpp
    ${PROJECT_SOURCE_DIR}/tests/*.hpp
    ${PROJECT_SOURCE_DIR}/tests/*.cpp)

if(VISOR_CLANG_FORMAT)
    add_custom_target(visor.check-format
        COMMAND ${VISOR_CLANG_FORMAT} --dry-run --Werror ${VISOR_FORMAT_SOURCES}
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "clang-format 检查格式")
endif()

file(GLOB_RECURSE VISOR_TIDY_SOURCES CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/*.cpp ${PROJECT_SOURCE_DIR}/tests/*.cpp
    ${PROJECT_SOURCE_DIR}/examples/*.cpp)

if(VISOR_CLANG_TIDY AND UNIX)
    # Win32-only files have no compile commands in this build.
    list(FILTER VISOR_TIDY_SOURCES EXCLUDE REGEX "/(bindings/win32/|win32_window_smoke\\.cpp$)")
    # The png example builds only under the image_png profile: the default
    # configure gives it no compile command and no libpng include path, so
    # tidy would parse it without its flags and report png.h as missing (CI
    # checks out only aex, so the path never exists there).
    list(FILTER VISOR_TIDY_SOURCES EXCLUDE REGEX "/png_roundtrip\\.cpp$")
    # The Cortex-M4 fixture is built by the board check with the newlib headers.
    list(FILTER VISOR_TIDY_SOURCES EXCLUDE REGEX "/tests/mcu/")
    # Tidy each font backend in the profile that provides its compile commands.
    if(VISOR_ENABLE_DESKTOP_FONTS)
        list(FILTER VISOR_TIDY_SOURCES EXCLUDE REGEX "/(font_database|text_layout)_stub\\.cpp$")
    else()
        list(FILTER VISOR_TIDY_SOURCES EXCLUDE REGEX "/((font_database|text_layout)_freetype\\.cpp$|tests/desktop/)")
    endif()
    # The fan-out lives in run_tidy.sh: one clang-tidy process per file
    # across every core, where a single process walks the whole list in
    # series and pins one core for minutes. The list rides in a generated
    # file (CMake lists are semicolon-joined, and embedding them in a
    # shell string splits the command).
    string(REPLACE ";" "\n" VISOR_TIDY_LINES "${VISOR_TIDY_SOURCES}")
    file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/tidy_files.txt CONTENT "${VISOR_TIDY_LINES}\n")
    add_custom_target(visor.check-tidy
        COMMAND /bin/sh ${PROJECT_SOURCE_DIR}/scripts/checks/run_tidy.sh
                ${VISOR_CLANG_TIDY} ${CMAKE_BINARY_DIR} < ${CMAKE_BINARY_DIR}/tidy_files.txt
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "clang-tidy 静态检查")
endif()

if(VISOR_DOXYGEN)
    add_custom_target(visor.docs
        COMMAND ${VISOR_DOXYGEN} ${PROJECT_SOURCE_DIR}/Doxyfile
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Doxygen 生成 API 文档")
endif()

enable_testing()
if(VISOR_ENABLE_TESTS)
    add_subdirectory(tests)
endif()
if(VISOR_ENABLE_EXAMPLES)
    add_subdirectory(examples)
endif()
