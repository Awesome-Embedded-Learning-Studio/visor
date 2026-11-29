/**
 * @file x11_window_host.hpp
 * @brief The X11 window host: the first real host, an X window carrying the
 * host table's entries.
 */

#pragma once

#include "visor/bindings/display.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/host.hpp"
#include "visor/bindings/submit_plan.hpp"

#include <X11/Xlib.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace visor::host::x11 {

/**
 * @brief The first real host: an X window carrying the table's three entries.
 *
 * open() connects a display, creates a canvas-sized window and returns a host
 * whose table talks to it. flush paints each region into a shadow frame (the
 * canvas packing) and hands its rectangle to a submission plan; the puts go
 * out when the next poll drains the plan, so a strip rebuild's five bands
 * leave as one batched flight behind a single flush. The shadow is what an
 * Expose replays without the core repainting anything: the host is the
 * screen's memory, same stance as the offscreen double. poll_event drains the
 * X queue: pointer and key words go through the B20 translation, Expose
 * repaints from the shadow at once (a repair is not a batch), and the window
 * manager's close request turns into close_requested() instead of an event.
 * clock_ms counts steady milliseconds.
 *
 * open() failing is a returned empty optional, never a crash: a missing
 * display is an answer, not an emergency. The window is pinned to the
 * scaled canvas size -- the canvas is compile-time shaped, a resize would
 * only add area nobody paints.
 */
class X11WindowHost {
  public:
    /**
     * @brief Connects a display and creates the window. display_name follows
     * XOpenDisplay: nullptr reads the environment's DISPLAY.
     *
     * scale blows the picture up at the last step: each canvas pixel lands
     * as a scale-by-scale block on the server, so an OLED-sized canvas is
     * readable on a desktop display. The factor must be a whole number on
     * purpose -- a fractional zoom makes some rows fatter than others, and
     * the 1bpp block look is this machine's own aesthetic anyway. The core
     * and the shadow stay 1:1; scaling touches only the window and the
     * final expand. A scale below 1 returns the empty optional, same line
     * as a missing display.
     */
    /**
     * format is the wire format the window accepts; a region in any other
     * format is refused and counted, the offscreen host's own line.
     *
     * @return The connected host, or empty when the display is missing or
     * the scale is below 1.
     */
    [[nodiscard]] static std::optional<X11WindowHost>
    open(const char* display_name, int width, int height, int scale = 1,
         PixelFormat format = PixelFormat::Mono1) noexcept;

    /** @brief Releases the window, the graphics context and the connection. */
    ~X11WindowHost();

    /** @brief Takes over another host's window and connection. */
    X11WindowHost(X11WindowHost&& other) noexcept;

    /**
     * @brief Takes over another host's window and connection, releasing
     * this one's first.
     * @return This host, after the takeover.
     */
    X11WindowHost& operator=(X11WindowHost&& other) noexcept;

    /** @brief Copying is deleted: the host owns a live connection. */
    X11WindowHost(const X11WindowHost&) = delete;

    /** @brief Copy assignment is deleted: the host owns a live connection. */
    X11WindowHost& operator=(const X11WindowHost&) = delete;

    /**
     * @brief The table a canvas submits to; handing this to the core is all a host is.
     * @return The host table, with this object as its context.
     */
    [[nodiscard]] HostTable table() noexcept;

    /**
     * @brief Whether the window manager's close word arrived.
     * The window manager's close word arrived: the loop's cue to leave.
     * @return True once the close word arrived; false until then.
     */
    [[nodiscard]] bool close_requested() const noexcept;

    /**
     * @brief Successful region submissions, full frames included.
     * @return The count of accepted regions since open().
     */
    [[nodiscard]] int flush_count() const noexcept;

    /**
     * @brief Refused submissions since open().
     * Refused submissions: wrong format, null pixels, an empty region, or a
     * rectangle leaving the window. Same refusal line as the offscreen host.
     * @return The count of refused regions.
     */
    [[nodiscard]] int rejected_count() const noexcept;

    /**
     * @brief Rectangles waiting in the submission plan.
     * Rectangles sitting in the submission plan, waiting for the poll that
     * drains them. A judgment's probe for the batching: five strips in, one
     * merged rectangle pending.
     * @return The count of planned, undrained rectangles.
     */
    [[nodiscard]] int pending_submissions() const noexcept;

    /**
     * @brief The host's own health: ok until the server answers with an error or
     * the link dies. A dead link is caught by the next poll's socket peek,
     * before Xlib is touched, so the caller learns of it instead of the
     * process exiting through Xlib's IO handling.
     * @return Ok until the server errs or the link dies, then the matching
     * worse status.
     */
    [[nodiscard]] HostStatus status() const noexcept;

    /**
     * @brief The last X protocol error code the server answered with, 0 before any.
     * @return The error code of the last protocol error; 0 before any.
     */
    [[nodiscard]] std::uint32_t last_error() const noexcept;

    /**
     * @brief X protocol errors recorded since open(); the ledger a judgment probes.
     * @return The count of recorded protocol errors.
     */
    [[nodiscard]] int error_count() const noexcept;

    /**
     * @brief The X window id, for judgments and tools that read the screen back.
     * @return The window the server knows this host by.
     */
    [[nodiscard]] Window window() const noexcept;

    /**
     * @brief The display connection, for judgments that put words into this host's
     * own queue (XPutBackEvent): this Xorg swallows XSendEvent even to the
     * sender, so the in-process seam is the honest one.
     * @return The live display connection.
     */
    [[nodiscard]] Display* display() const noexcept;

  private:
    X11WindowHost() = default;

    static void flush_thunk(void* context, const FlushRegion& region) noexcept;
    static bool poll_event_thunk(void* context, Event& out) noexcept;
    static std::uint64_t clock_thunk(void* context) noexcept;
    void handle_flush(const FlushRegion& region) noexcept;
    bool poll_one(Event& out) noexcept;
    void paint_shadow(const FlushRegion& region) noexcept;
    void put_region(base::RectI area) noexcept;
    void drain_submissions() noexcept;
    [[nodiscard]] std::uint32_t canvas_pixel_word(const std::uint8_t* row,
                                                  std::size_t x) const noexcept;
    void release() noexcept;

    /**
     * Points the process-wide error handler at this host: Xlib delivers a
     * protocol error asynchronously, and the handler must know whose window
     * it is. Every touch of Xlib arms first.
     */
    void arm() const noexcept;

    /**
     * The connection still answers: one non-blocking socket peek, no Xlib
     * call. False means the server closed its end.
     */
    [[nodiscard]] bool connection_alive() noexcept;

    void note_error(std::uint32_t code) noexcept;
    void note_disconnected() noexcept;

    /**
     * Xlib's process-wide error handler. Instead of Xlib's default treatment
     * (print and exit), the word lands in the armed host's ledger.
     */
    static int on_x_error(Display* display, XErrorEvent* error) noexcept;
    static inline X11WindowHost* s_target = nullptr;

    Display* display_ = nullptr;
    Window window_ = None;
    GC gc_ = nullptr;
    Atom wm_protocols_atom_ = None;
    Atom wm_delete_atom_ = None;
    int depth_ = 0;
    PixelFormat format_ = PixelFormat::Mono1;
    std::uint32_t lit_word_ = 0;
    std::uint32_t red_mask_ = 0;
    std::uint32_t green_mask_ = 0;
    std::uint32_t blue_mask_ = 0;
    int width_ = 0;
    int height_ = 0;
    int scale_ = 1;
    bool close_requested_ = false;
    int flush_count_ = 0;
    int rejected_count_ = 0;
    HostStatus status_ = HostStatus::Ok;
    std::uint32_t last_error_ = 0;
    int error_count_ = 0;
    std::vector<std::uint8_t> shadow_;    // the screen's memory, format_ packing
    std::vector<std::uint32_t> expanded_; // one region's worth of 32bpp words
    SubmitPlan plan_;                     // the batch between regions and puts
};

} // namespace visor::host::x11
