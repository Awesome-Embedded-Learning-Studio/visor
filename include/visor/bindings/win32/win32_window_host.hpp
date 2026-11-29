/**
 * @file win32_window_host.hpp
 * @brief Native Windows window and event adapter for the visor raster core.
 */

#pragma once

#include "visor/bindings/host.hpp"

#include <memory>

namespace visor::host::win32 {

/** @brief Owns a Win32 window and its retained frame, on the creating thread. */
class Win32WindowHost {
  public:
    /** @brief Creates an unopened host. */
    Win32WindowHost() noexcept;
    /** @brief Destroys the window, if still open. */
    ~Win32WindowHost();

    Win32WindowHost(const Win32WindowHost&) = delete;
    Win32WindowHost& operator=(const Win32WindowHost&) = delete;

    /**
     * @brief Opens a resizable window with a fixed logical canvas size.
     * @param[in] title Null-terminated window title.
     * @param[in] size Logical canvas size in pixels.
     * @param[in] scale Initial integer display scale.
     * @param[in] format Pixel format accepted from the canvas.
     * @return True on success, false on failure or if the host was already opened.
     */
    [[nodiscard]] bool open(const wchar_t* title, base::SizeI size, int scale,
                            PixelFormat format) noexcept;

    /**
     * @brief Returns callbacks whose context is valid until host destruction.
     * @return Host table for an opened window, or an empty table before opening.
     */
    [[nodiscard]] HostTable table() noexcept;

    /**
     * @brief Checks whether the window closed while polling for events.
     * @return True when no window is open.
     */
    [[nodiscard]] bool close_requested() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace visor::host::win32
