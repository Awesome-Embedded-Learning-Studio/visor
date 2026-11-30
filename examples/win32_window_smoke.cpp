#include "visor/bindings/win32/win32_window_host.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <variant>

namespace {
using namespace visor::host;

bool check(bool result, const char* message) noexcept {
    if (!result) {
        std::fprintf(stderr, "visor Win32 smoke: %s\n", message);
    }
    return result;
}

bool check_pointer(const HostTable& table, HWND window) noexcept {
    // A resizable window can be larger than its requested size on some desktops.
    // Use the middle of the actual client area to exercise the coordinate mapping.
    RECT client{};
    if (!::GetClientRect(window, &client) || client.right < 2 || client.bottom < 2) {
        return false;
    }
    constexpr int kWidth = 48;
    constexpr int kHeight = 32;
    const LONG x = client.right / 2;
    const LONG y = client.bottom / 2;
    const int expected_x = static_cast<int>(x * kWidth / client.right);
    const int expected_y = static_cast<int>(y * kHeight / client.bottom);
    const LPARAM position = MAKELPARAM(x, y);
    if (!::PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, position) ||
        !::PostMessageW(window, WM_LBUTTONUP, 0, position)) {
        return false;
    }
    bool down = false;
    Event event;
    while (poll(table, event)) {
        if (const auto* press = std::get_if<PointerDown>(&event)) {
            down = press->button == 1 && press->pos.x == expected_x && press->pos.y == expected_y;
        } else if (const auto* release = std::get_if<PointerUp>(&event)) {
            return down && release->button == 1 && release->pos.x == expected_x &&
                   release->pos.y == expected_y;
        }
    }
    return false;
}

bool check_keyboard(const HostTable& table, HWND window) noexcept {
    if (!::PostMessageW(window, WM_KEYDOWN, VK_TAB, 0) ||
        !::PostMessageW(window, WM_KEYUP, VK_TAB, 0) || !::PostMessageW(window, WM_CHAR, L'A', 0)) {
        return false;
    }
    bool press = false;
    bool release = false;
    Event event;
    while (poll(table, event)) {
        if (const auto* key = std::get_if<KeyDown>(&event)) {
            if (key->code == kKeyTab) {
                press = true;
            } else if (key->code == 'A') {
                return press && release;
            }
        } else if (const auto* released_key = std::get_if<KeyUp>(&event)) {
            release = press && released_key->code == kKeyTab;
        }
    }
    return false;
}
} // namespace

int main() {
    constexpr wchar_t title[] = L"Visor Win32 smoke";
    visor::host::win32::Win32WindowHost host;
    if (!check(host.open(title, {.w = 48, .h = 32}, 2, PixelFormat::Mono1), "open failed")) {
        return 1;
    }
    HWND window = ::FindWindowW(nullptr, title);
    if (!check(window != nullptr && ::IsWindowVisible(window), "window is not visible")) {
        return 1;
    }
    const auto table = host.table();
    constexpr std::array<std::uint8_t, 4> pixels{0xff, 0x00, 0xff, 0x00};
    if (!check(submit_region(table, {.pos = {4, 4}, .size = {8, 2}}, pixels.data(), 2),
               "pixel submission failed") ||
        !check(::UpdateWindow(window) != 0, "window paint failed") ||
        !check(check_pointer(table, window), "pointer press/release or scaling failed") ||
        !check(check_keyboard(table, window), "keyboard press/release or text failed")) {
        return 1;
    }
    if (!check(::PostMessageW(window, WM_CLOSE, 0, 0) != 0, "failed to post close")) {
        return 1;
    }
    Event event;
    while (poll(table, event)) {
    }
    return check(host.close_requested(), "close did not destroy the window") ? 0 : 1;
}
