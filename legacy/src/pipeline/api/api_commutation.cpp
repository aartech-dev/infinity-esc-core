/*
 * src/pipeline/api/api_commutation.cpp
 * [placeholder-version: api_commutation.cpp v2]
 *
 * Core implementation:
 *   - Simple 6-step commutation.
 *   - No FOC, no sine PWM, minimal CPU usage.
 *   - Basic support for Drive / Brake / Coast modes.
 *
 * NOTE:
 *   - Brake and Coast mapping to actual transistor states is board/MCU specific.
 *     Core only provides a very simple duty pattern. Board-level HAL may refine it.
 */

#include <inf_esc_core/pipeline/api/api_commutation.hpp>
#include <inf_esc_core/hal/hal_pwm.hpp>

#include <cmath>
#include <utility>

namespace inf_esc_core::pipeline::commutation {

namespace {

Mode               g_mode    = Mode::SixStep;
CommutationInputs  g_inputs  {};
CommutationOutputs g_outputs {};

inline float deg_to_rad(float deg) {
    return deg * (3.14159265358979323846f / 180.0f);
}

inline float wrap_0_2pi(float x) {
    constexpr float TWO_PI = 6.28318530717958647692f;
    x = std::fmod(x, TWO_PI);
    if (x < 0.0f) x += TWO_PI;
    return x;
}

inline float clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

// Map angle to six-step sector index 0..5
inline std::uint8_t sector_from_angle(float theta_e) {
    constexpr float TWO_PI = 6.28318530717958647692f;
    constexpr float SECTOR_WIDTH = TWO_PI / 6.0f;
    theta_e = wrap_0_2pi(theta_e);
    return static_cast<std::uint8_t>(theta_e / SECTOR_WIDTH) % 6;
}

// Very simple 6-step pattern: one phase high, one low, one neutral.
// This is intentionally basic and MCU-friendly.
inline void six_step_drive(const CommutationInputs& in, CommutationOutputs& out) {
    const float theta_eff = in.theta_e_rad + deg_to_rad(in.advance_deg);
    const std::uint8_t sec = sector_from_angle(theta_eff);

    // Clamp throttle
    float d = clamp01(in.throttle_norm);

    // Apply a light modulation scaling with vbus_norm
    // (mainly useful on RC side where vbus_norm reflects battery sag).
    const float vscale = clamp01(in.vbus_norm);
    d *= vscale;

    float da = 0.5f, db = 0.5f, dc = 0.5f;

    // Basic 6-step pattern (A,B,C)
    switch (sec) {
        case 0: da = d;   db = 0.0f; dc = 0.5f; break;
        case 1: da = d;   db = 0.5f; dc = 0.0f; break;
        case 2: da = 0.5f;db = d;    dc = 0.0f; break;
        case 3: da = 0.0f;db = d;    dc = 0.5f; break;
        case 4: da = 0.0f;db = 0.5f; dc = d;    break;
        case 5: da = 0.5f;db = 0.0f; dc = d;    break;
        default: break;
    }

    if (in.direction == Direction::Reverse) {
        // Simple swap for reverse direction: swap A and B phases.
        std::swap(da, db);
    }

    out.duty_a = clamp01(da);
    out.duty_b = clamp01(db);
    out.duty_c = clamp01(dc);
}

// Very simple brake mapping:
// - For now, map to "all phases low" (duty ~0.0). Board/MCU specific HAL
//   may refine how this maps to actual transistors for strong/weak brake.
inline void apply_brake(CommutationOutputs& out) {
    out.duty_a = 0.0f;
    out.duty_b = 0.0f;
    out.duty_c = 0.0f;
}

// Coast mapping:
// - All duties zero -> ESC should freewheel phases (no active braking).
inline void apply_coast(CommutationOutputs& out) {
    out.duty_a = 0.0f;
    out.duty_b = 0.0f;
    out.duty_c = 0.0f;
}

} // namespace

void init() noexcept {
    g_mode    = Mode::SixStep;
    g_inputs  = {};
    g_outputs = {};
    hal::pwm_init();
}

void set_mode(Mode mode) noexcept {
    (void)mode;
    g_mode = Mode::SixStep;
}

Mode current_mode() noexcept {
    return g_mode;
}

void set_inputs(const CommutationInputs& in) noexcept {
    g_inputs = in;
}

void update(float /*dt_s*/) noexcept {
    // Select behavior by OutputMode
    switch (g_inputs.mode) {
        case OutputMode::Drive:
            six_step_drive(g_inputs, g_outputs);
            break;
        case OutputMode::Brake:
            apply_brake(g_outputs);
            break;
        case OutputMode::Coast:
        default:
            apply_coast(g_outputs);
            break;
    }

    // Push duties to HAL
    hal::pwm_set_duties(g_outputs.duty_a,
                        g_outputs.duty_b,
                        g_outputs.duty_c);
}

CommutationOutputs outputs() noexcept {
    return g_outputs;
}

} // namespace inf_esc_core::pipeline::commutation
