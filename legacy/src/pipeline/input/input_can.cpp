/*
* @file input_can.cpp
 * @brief HAL-level CAN input backend implementation for Core.
 *
 * Relies on HAL 'can_input_*' hooks to fetch normalized throttle data.
 *
 * [placeholder-version: input_can.cpp v2]
 */

#include <inf_esc_core/pipeline/input/input_can.hpp>
#include <inf_esc_core/hal/hal_can.hpp>

namespace inf_esc_core::pipeline::input::can_backend {

namespace {
float g_last_throttle = 0.0f;

inline float clamp01(float v) noexcept {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}
} // namespace

void init() noexcept {
    hal::can_input_init();
}

float throttle_normalized() noexcept {
    float v = g_last_throttle;
    if (hal::can_input_fetch_normalized(v)) {
        g_last_throttle = clamp01(v);
    }
    return g_last_throttle;
}

std::uint32_t flags() noexcept {
    return hal::can_input_flags();
}

} // namespace inf_esc_core::pipeline::input::can_backend
