#include "visor/bindings/wayland/key_repeat.hpp"

#include <cstdint>
#include <optional>

namespace visor::host::wayland {

void KeyRepeat::configure(std::int32_t rate, std::int32_t delay_ms, std::uint64_t now_us) noexcept {
    if (rate <= 0 || delay_ms < 0) {
        interval_us_ = 0;
        cancel();
        return;
    }
    const auto frequency = static_cast<std::uint64_t>(rate);
    interval_us_ = (1'000'000 + frequency - 1) / frequency;
    delay_us_ = static_cast<std::uint64_t>(delay_ms) * 1000;
    if (key_.has_value()) {
        next_us_ = now_us + delay_us_;
    }
}

void KeyRepeat::key(std::uint32_t code, bool pressed, bool repeatable,
                    std::uint64_t now_us) noexcept {
    if (!pressed) {
        if (key_ == code) {
            cancel();
        }
    } else if (repeatable && interval_us_ != 0) {
        key_ = code;
        next_us_ = now_us + delay_us_;
    }
}

std::optional<std::uint32_t> KeyRepeat::poll(std::uint64_t now_us) noexcept {
    if (!key_.has_value() || now_us < next_us_) {
        return std::nullopt;
    }
    next_us_ += (((now_us - next_us_) / interval_us_) + 1) * interval_us_;
    return key_;
}

} // namespace visor::host::wayland
