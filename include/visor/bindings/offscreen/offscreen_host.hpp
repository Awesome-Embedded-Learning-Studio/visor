/**
 * @file offscreen_host.hpp
 * @brief The offscreen host: a fake screen in PC memory, the first filler of
 * the host table and the judgment double.
 */

#pragma once

#include "visor/base/containers/ring_queue.hpp"
#include "visor/base/geometry/point.hpp"
#include "visor/bindings/display.hpp"
#include "visor/bindings/events.hpp"
#include "visor/bindings/host.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace visor::host {

/**
 * @brief A fake screen living in PC memory: the first host to fill the table.
 *
 * Receives any in-bounds region (the full frame is just the largest one),
 * counts what it refuses, feeds scripted events and a scripted clock for the
 * core to poll, and can dump itself as a PBM image. The OLED and Cinux hosts
 * of later tiers grow from this same shape: fill the table, keep a frame,
 * decode nothing but pixels.
 *
 * This header is the PC half of the old bindings/host.hpp, split off in B4: a
 * freestanding build (MCU, Cinux kernel) includes host.hpp for the table alone
 * and never sees the heap container this double runs on. The stdlib whitelist
 * covers the core side; the frame buffer here is an explicit, documented
 * exception that never leaks back into core-side headers.
 */
class OffscreenHost {
  public:
    /** @brief Builds the mono double, unchanged: a Mono1 screen of this size. */
    OffscreenHost(int width, int height);

    /**
     * @brief Builds the same double speaking one chosen format.
     * The same double speaking another format. A submission whose format is
     * not this host's is refused and counted, same as one out of bounds.
     */
    OffscreenHost(int width, int height, PixelFormat format);

    /**
     * Total ch2 feed capacity. The ring holds one fewer than this (one slot
     * stays empty to tell full from empty), so the default feed takes fifteen
     * events; a fuller host raises the number, nothing else changes.
     */
    static constexpr std::size_t kFeedCapacity = 16;

    /**
     * @brief The table a canvas submits to; handing this to the core is all a host is.
     * Building the channel is not a const act: the table carries mutable access.
     * @return The host table, with this host as its context.
     */
    [[nodiscard]] HostTable table() noexcept;

    /**
     * @brief Reads a received mono pixel; out-of-bounds reads as unlit, and a color
     * host answers false (use get_pixel there).
     * @return True when the pixel is lit; false when unlit, out of bounds or
     * the host is color.
     */
    [[nodiscard]] bool get(base::PointI p) const noexcept;

    /**
     * @brief Reads a received pixel in this host's own format, widened to 32 bits:
     * Mono1 answers 0 or 1, RGB565 the 16-bit word, XRGB8888 the 0xAARRGGBB
     * word. Out-of-bounds reads as zero.
     * @return The pixel widened to 32 bits; zero when out of bounds.
     */
    [[nodiscard]] std::uint32_t get_pixel(base::PointI p) const noexcept;

    /**
     * @brief The format this host accepts.
     * @return The PixelFormat every submission must carry.
     */
    [[nodiscard]] PixelFormat format() const noexcept;

    /**
     * @brief Successful region receptions, full frames included.
     * @return The count of accepted regions since construction.
     */
    [[nodiscard]] int flush_count() const noexcept;

    /**
     * @brief Refused submissions since construction.
     * Refused submissions: wrong format, null pixels, an empty region, or a
     * rectangle leaving the frame.
     * @return The count of refused regions.
     */
    [[nodiscard]] int rejected_count() const noexcept;

    /**
     * @brief Feeds one synthetic event for the core to poll through the table.
     * Returns false when the feed is full: the newcomer is dropped and
     * counted, the residents untouched. Dropping is a host decision, and a
     * test double reports its own drops.
     * @return True when the feed took the event; false when it dropped the
     * newcomer.
     */
    [[nodiscard]] bool push_event(const Event& event) noexcept;

    /**
     * @brief Events the feed refused since construction.
     * @return The count of dropped events.
     */
    [[nodiscard]] int dropped_event_count() const noexcept;

    /**
     * @brief Advances the scripted clock by a delta of milliseconds.
     * Advances the scripted clock. std::uint64_t arithmetic wraps past the
     * top of its range on purpose: that is the ch2 wraparound lesson, and
     * durations stay correct under unsigned subtraction.
     */
    void advance_ms(std::uint64_t delta) noexcept;

    /**
     * @brief Writes the received frame as a binary PBM (P4), the debug image format.
     * Mono1 only: a color frame has no PBM spelling, so a color host answers
     * false rather than writing a misleading picture.
     * @return True when the file was written; false for a color host or a
     * failed write.
     */
    [[nodiscard]] bool save_pbm(std::string_view path) const noexcept;

  private:
    /**
     * The table's flush callback: recovers the host from the context and
     * hands the region to handle_flush.
     */
    static void flush_thunk(void* context, const FlushRegion& region) noexcept;
    static bool poll_event_thunk(void* context, Event& out) noexcept;
    static std::uint64_t clock_thunk(void* context) noexcept;
    void handle_flush(const FlushRegion& region) noexcept;

    int width_ = 0;
    int height_ = 0;
    PixelFormat format_ = PixelFormat::Mono1;
    int flush_count_ = 0;
    int rejected_count_ = 0;
    int dropped_event_count_ = 0;
    std::uint64_t now_ms_ = 0;
    base::container::RingQueue<Event, kFeedCapacity> feed_;
    std::vector<std::uint8_t> frame_; // the canvas packing of format_
};

/**
 * @brief Writes rows as a binary PBM (P4): "P4\n<w> <h>\n", then packed rows.
 * @return True when the file opened and every row went out; false when the
 * write failed.
 */
[[nodiscard]] bool write_pbm(std::string_view path, int width, int height,
                             std::span<const std::uint8_t> rows, std::size_t stride_bytes) noexcept;

} // namespace visor::host
