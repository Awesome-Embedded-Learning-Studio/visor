#include "visor/bindings/win32/win32_window_host.hpp"

#include "visor/base/containers/ring_queue.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/pointer_words.hpp"
#include "visor/canvas/pixel_convert.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <utility>

namespace visor::host::win32 {
namespace {
constexpr wchar_t kWindowClass[] = L"AELS.Visor.Window";
constexpr DWORD kWindowStyle = WS_OVERLAPPEDWINDOW;

bool key_held(int key) noexcept {
    return ::GetKeyState(key) < 0;
}

Modifiers modifiers() noexcept {
    return {.shift = key_held(VK_SHIFT),
            .ctrl = key_held(VK_CONTROL),
            .alt = key_held(VK_MENU),
            .super = key_held(VK_LWIN) || key_held(VK_RWIN)};
}

constexpr std::uint32_t named_key(WPARAM key) noexcept {
    switch (key) {
        case VK_ESCAPE:
            return kKeyEscape;
        case VK_BACK:
            return kKeyBackspace;
        case VK_TAB:
            return kKeyTab;
        case VK_RETURN:
            return kKeyEnter;
        case VK_SPACE:
            return kCharSpace;
        case VK_UP:
            return kKeyUp;
        case VK_DOWN:
            return kKeyDown;
        case VK_LEFT:
            return kKeyLeft;
        case VK_RIGHT:
            return kKeyRight;
        default:
            return 0;
    }
}

constexpr std::uint32_t button_number(UINT message) noexcept {
    switch (message) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
            return kPointerPrimary;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            return kPointerMiddle;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            return kPointerSecondary;
        default:
            return 0;
    }
}

static_assert(named_key(VK_ESCAPE) == kKeyEscape);
static_assert(button_number(WM_LBUTTONDOWN) == 1 && button_number(WM_LBUTTONUP) == 1);
static_assert(button_number(WM_MBUTTONDOWN) == 2 && button_number(WM_MBUTTONUP) == 2);
static_assert(button_number(WM_RBUTTONDOWN) == 3 && button_number(WM_RBUTTONUP) == 3);

int logical_axis(LONG position, int logical_size, LONG client_size) noexcept {
    if (position < 0 || client_size <= 0) {
        return -1;
    }
    return static_cast<int>(static_cast<std::int64_t>(position) * logical_size / client_size);
}

std::uint32_t pixel_at(PixelFormat format, const std::uint8_t* row, std::size_t column) noexcept {
    switch (format) {
        case PixelFormat::Mono1:
            return canvas::Mono1Traits::load(row, column) ? 0x00ffffffU : 0U;
        case PixelFormat::RGB565:
            return canvas::rgb565_to_xrgb8888(canvas::Rgb565Traits::load(row, column));
        case PixelFormat::XRGB8888:
            return canvas::Xrgb8888Traits::load(row, column);
    }
    return 0;
}
} // namespace

struct Win32WindowHost::State {
    HWND window = nullptr;
    base::SizeI size{};
    PixelFormat format = PixelFormat::Mono1;
    std::unique_ptr<std::uint32_t[]> frame;
    base::container::RingQueue<Event, 128> events;
    std::uint32_t held_button = 0;
    std::uint32_t high_surrogate = 0;
    int pending_wheel_x = 0;
    int pending_wheel_y = 0;

    void enqueue(Event event) noexcept { [[maybe_unused]] const bool queued = events.push(event); }

    base::PointI logical_point(POINT point) const noexcept {
        RECT client{};
        ::GetClientRect(window, &client);
        return {logical_axis(point.x, size.w, client.right),
                logical_axis(point.y, size.h, client.bottom)};
    }

    void flush(const FlushRegion& region) noexcept {
        const auto& [pos, extent] = region.rect;
        if (window == nullptr || region.pixels == nullptr || region.format != format ||
            extent.w <= 0 || extent.h <= 0 || pos.x < 0 || pos.y < 0 || pos.x > size.w - extent.w ||
            pos.y > size.h - extent.h ||
            region.stride_bytes < row_bytes(format, static_cast<std::size_t>(extent.w)) ||
            region.stride_bytes >
                std::numeric_limits<std::size_t>::max() / static_cast<std::size_t>(extent.h)) {
            return;
        }
        for (int y = 0; y < extent.h; ++y) {
            const auto* source = region.pixels + static_cast<std::size_t>(y) * region.stride_bytes;
            auto* dest = frame.get() + static_cast<std::size_t>(pos.y + y) * size.w + pos.x;
            for (int x = 0; x < extent.w; ++x) {
                dest[x] = pixel_at(format, source, static_cast<std::size_t>(x));
            }
        }
        // Win32 coalesces invalidations. The retained frame also serves an expose or resize.
        ::InvalidateRect(window, nullptr, FALSE);
    }

    void paint() const noexcept {
        PAINTSTRUCT paint_state{};
        HDC dc = ::BeginPaint(window, &paint_state);
        RECT client{};
        ::GetClientRect(window, &client);
        BITMAPINFO bitmap{};
        bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth = size.w;
        bitmap.bmiHeader.biHeight = -size.h;
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        bitmap.bmiHeader.biCompression = BI_RGB;
        ::SetStretchBltMode(dc, COLORONCOLOR);
        ::StretchDIBits(dc, 0, 0, client.right, client.bottom, 0, 0, size.w, size.h, frame.get(),
                        &bitmap, DIB_RGB_COLORS, SRCCOPY);
        ::EndPaint(window, &paint_state);
    }

    void text(WPARAM word) noexcept {
        auto code = static_cast<std::uint32_t>(word);
        if (code >= 0xd800 && code <= 0xdbff) {
            high_surrogate = code;
            return;
        }
        const auto high = std::exchange(high_surrogate, 0U);
        if (code >= 0xdc00 && code <= 0xdfff) {
            if (high == 0) {
                return;
            }
            code = 0x10000U + (high - 0xd800U) * 0x400U + (code - 0xdc00U);
        }
        // Space comes from the physical key so its release can activate a button.
        if (code > kCharSpace && code != 0x7f && code != kKeyLeft && code != kKeyRight &&
            code != kKeyUp && code != kKeyDown) {
            enqueue(KeyDown{.code = code, .modifiers = modifiers()});
        }
    }

    void pointer_button(UINT message, base::PointI point) noexcept {
        const std::uint32_t button = button_number(message);
        if (message == WM_LBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_RBUTTONDOWN) {
            // The router handles one active press, even if several buttons are held.
            if (held_button == 0) {
                held_button = button;
                ::SetCapture(window);
                enqueue(PointerDown{.button = button, .pos = point, .modifiers = modifiers()});
            }
        } else if (held_button == button) {
            held_button = 0;
            enqueue(PointerUp{.button = button, .pos = point});
            if (::GetCapture() == window) {
                ::ReleaseCapture();
            }
        }
    }

    void pointer_wheel(UINT message, WPARAM word, POINT point) noexcept {
        if (!::ScreenToClient(window, &point)) {
            return;
        }
        const bool horizontal = message == WM_MOUSEHWHEEL;
        int& pending = horizontal ? pending_wheel_x : pending_wheel_y;
        const int delta = GET_WHEEL_DELTA_WPARAM(word);
        pending += horizontal ? delta : -delta;
        const int detents = pending / WHEEL_DELTA;
        pending %= WHEEL_DELTA;
        if (detents != 0) {
            enqueue(PointerWheel{.dx = horizontal ? detents : 0,
                                 .dy = horizontal ? 0 : detents,
                                 .pos = logical_point(point),
                                 .modifiers = modifiers()});
        }
    }

    bool poll(Event& out) noexcept {
        MSG message{};
        while (!events.pop(out)) {
            if (window == nullptr || !::PeekMessageW(&message, window, 0, 0, PM_REMOVE)) {
                return false;
            }
            if (message.message == WM_QUIT) {
                ::PostQuitMessage(static_cast<int>(message.wParam));
                ::DestroyWindow(window);
                return false;
            }
            ::TranslateMessage(&message);
            ::DispatchMessageW(&message);
        }
        return true;
    }

    LRESULT handle_message(HWND handle, UINT message, WPARAM word, LPARAM data) noexcept {
        switch (message) {
            case WM_PAINT:
                paint();
                return 0;
            case WM_SIZE:
                ::InvalidateRect(handle, nullptr, FALSE);
                return 0;
            case WM_ERASEBKGND:
                return 1;
            case WM_MOUSEMOVE:
                enqueue(
                    PointerMove{.pos = logical_point({GET_X_LPARAM(data), GET_Y_LPARAM(data)})});
                return 0;
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_MBUTTONDOWN:
            case WM_MBUTTONUP:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
                pointer_button(message, logical_point({GET_X_LPARAM(data), GET_Y_LPARAM(data)}));
                return 0;
            case WM_CAPTURECHANGED:
                if (held_button != 0) {
                    enqueue(PointerUp{.button = std::exchange(held_button, 0U), .pos = {-1, -1}});
                }
                return 0;
            case WM_MOUSEWHEEL:
            case WM_MOUSEHWHEEL:
                pointer_wheel(message, word, {GET_X_LPARAM(data), GET_Y_LPARAM(data)});
                return 0;
            case WM_KEYDOWN:
            case WM_KEYUP:
                if (const auto code = named_key(word); code != 0) {
                    if (message == WM_KEYDOWN) {
                        enqueue(KeyDown{.code = code, .modifiers = modifiers()});
                    } else {
                        enqueue(KeyUp{.code = code, .modifiers = modifiers()});
                    }
                }
                return 0;
            case WM_CHAR:
                text(word);
                return 0;
            case WM_KILLFOCUS:
                high_surrogate = 0;
                break;
            case WM_CLOSE:
                ::DestroyWindow(handle);
                return 0;
            case WM_NCDESTROY:
                ::SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
                window = nullptr;
                break;
            default:
                break;
        }
        return ::DefWindowProcW(handle, message, word, data);
    }

    static LRESULT CALLBACK window_proc(HWND handle, UINT message, WPARAM word,
                                        LPARAM data) noexcept {
        if (message == WM_NCCREATE) {
            const auto& create = *reinterpret_cast<const CREATESTRUCTW*>(data);
            auto* state = static_cast<State*>(create.lpCreateParams);
            ::SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
            state->window = handle;
        }
        auto* state = reinterpret_cast<State*>(::GetWindowLongPtrW(handle, GWLP_USERDATA));
        return state != nullptr ? state->handle_message(handle, message, word, data)
                                : ::DefWindowProcW(handle, message, word, data);
    }
};

Win32WindowHost::Win32WindowHost() noexcept = default;

Win32WindowHost::~Win32WindowHost() {
    if (!close_requested()) {
        ::DestroyWindow(state_->window);
    }
}

bool Win32WindowHost::open(const wchar_t* title, base::SizeI size, int scale,
                           PixelFormat format) noexcept {
    if (state_ != nullptr || title == nullptr || size.w <= 0 || size.h <= 0 || scale <= 0 ||
        size.w > 32767 / scale || size.h > 32767 / scale) {
        return false;
    }
    auto state = std::unique_ptr<State>{new (std::nothrow) State};
    if (state == nullptr) {
        return false;
    }
    state->frame.reset(new (std::nothrow)
                           std::uint32_t[static_cast<std::size_t>(size.w) * size.h]{});
    if (state->frame == nullptr) {
        return false;
    }
    state->size = size;
    state->format = format;

    HINSTANCE instance = ::GetModuleHandleW(nullptr);
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = &State::window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = ::LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW
    window_class.lpszClassName = kWindowClass;
    if (::RegisterClassW(&window_class) == 0 && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    RECT bounds{.left = 0, .top = 0, .right = size.w * scale, .bottom = size.h * scale};
    if (!::AdjustWindowRectEx(&bounds, kWindowStyle, FALSE, 0)) {
        return false;
    }
    HWND handle =
        ::CreateWindowExW(0, kWindowClass, title, kWindowStyle, CW_USEDEFAULT, CW_USEDEFAULT,
                          bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr,
                          instance, state.get());
    if (handle == nullptr) {
        return false;
    }
    state_ = std::move(state);
    ::ShowWindow(handle, SW_SHOWNORMAL);
    return true;
}

HostTable Win32WindowHost::table() noexcept {
    if (close_requested()) {
        return {};
    }
    return {
        .flush =
            [](void* context, const FlushRegion& region) noexcept {
                static_cast<State*>(context)->flush(region);
            },
        .poll_event = [](void* context,
                         Event& out) noexcept { return static_cast<State*>(context)->poll(out); },
        .clock_ms = [](void*) noexcept -> std::uint64_t { return ::GetTickCount64(); },
        .context = state_.get(),
        .info = {.screen = state_->size, .format = state_->format},
    };
}

bool Win32WindowHost::close_requested() const noexcept {
    return state_ == nullptr || state_->window == nullptr;
}

} // namespace visor::host::win32
