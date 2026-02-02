#pragma once
/*
 * include/inf_esc_core/angle/angle_mini_provider.hpp
 * [placeholder-version: angle_mini_provider.hpp v2]
 *
 * "Taster" / "Sample" implementation shipped in Core:
 * - Tiny linear correction model: y = a0 + a1*x1 + a2*x2
 * - Minimal dynamic lead/lag based on either normalized power fraction or voltage
 *
 * Design goals:
 * - Disabled by default (opt-in via INF_ESC_CORE_ENABLE_MINI_ANGLE=1)
 * - No HAL, no RTOS, fully deterministic, tiny footprint
 * - Engine remains free to install richer providers (2D/3D maps, adaptive logic)
 *
 * Build-time configuration (all optional):
 *   INF_ESC_CORE_ENABLE_MINI_ANGLE=0/1          // default: 0 (disabled)
 *
 *   // Choose driving signal for lead (EXACTLY ONE should be 1)
 *   INF_ESC_CORE_MINI_USE_POWER=1               // use normalized power fraction [0..1]
 *   INF_ESC_CORE_MINI_USE_VOLT =1               // use normalized voltage       [0..1]
 *   // (default if both undefined -> POWER)
 *
 *   // Linear correction coefficients (units: your pipeline units, e.g. deg)
 *   INF_ESC_CORE_MINI_A0=0.0f
 *   INF_ESC_CORE_MINI_A1=0.0032f
 *   INF_ESC_CORE_MINI_A2=-0.0018f
 *
 *   // Lead curve (piecewise: torque-biased under threshold, speed-biased above)
 *   INF_ESC_CORE_MINI_THRESHOLD = 0.5f          // split point in [0..1]
 *   INF_ESC_CORE_MINI_LEAD_LOW  = -3.0f         // degrees below threshold (lag -> torque)
 *   INF_ESC_CORE_MINI_LEAD_HIGH =  18.0f        // degrees at 1.0 (lead -> speed)
 *
 * Runtime API (callable from your control loop / overlay TU):
 *   void inf_esc_core::angle::mini_set_power_fraction(float f01);   // if POWER mode
 *   void inf_esc_core::angle::mini_set_voltage_norm(float v01);     // if VOLT mode
 *   void inf_esc_core::angle::install_mini_angle_once();            // registers callbacks
 *
 * Notes:
 * - The advance callback ignores RPM; it reads the selected normalized signal
 *   (power fraction or voltage) pushed via the setters above.
 * - If neither setter is called, the signal defaults to 0.0f (pure torque bias).
 */

#include <inf_esc_core/angle/angle_api.hpp>

#ifndef INF_ESC_CORE_ENABLE_MINI_ANGLE
#define INF_ESC_CORE_ENABLE_MINI_ANGLE 0
#endif

// --- Select signal source (default: POWER) ---
#if !defined(INF_ESC_CORE_MINI_USE_POWER) && !defined(INF_ESC_CORE_MINI_USE_VOLT)
#  define INF_ESC_CORE_MINI_USE_POWER 1
#endif

// --- Linear correction defaults ---
#ifndef INF_ESC_CORE_MINI_A0
#define INF_ESC_CORE_MINI_A0 0.0f
#endif
#ifndef INF_ESC_CORE_MINI_A1
#define INF_ESC_CORE_MINI_A1 0.0032f
#endif
#ifndef INF_ESC_CORE_MINI_A2
#define INF_ESC_CORE_MINI_A2 -0.0018f
#endif

// --- Lead curve defaults ---
#ifndef INF_ESC_CORE_MINI_THRESHOLD
#define INF_ESC_CORE_MINI_THRESHOLD 0.5f
#endif
#ifndef INF_ESC_CORE_MINI_LEAD_LOW
#define INF_ESC_CORE_MINI_LEAD_LOW -3.0f
#endif
#ifndef INF_ESC_CORE_MINI_LEAD_HIGH
#define INF_ESC_CORE_MINI_LEAD_HIGH 18.0f
#endif

namespace inf_esc_core::angle {

#if INF_ESC_CORE_ENABLE_MINI_ANGLE

// ---------- Runtime signal storage ----------
namespace _mini_detail {
    // Normalized inputs in [0..1]. Only one is actually used depending on mode.
    static float s_power_fraction = 0.0f;
    static float s_voltage_norm   = 0.0f;

    // Clamp helper
    inline float clamp01(float v) {
        if (v < 0.0f) return 0.0f;
        if (v > 1.0f) return 1.0f;
        return v;
    }
}

// Push current normalized power fraction [0..1] from your control loop.
inline void mini_set_power_fraction(float f01) {
#if defined(INF_ESC_CORE_MINI_USE_POWER) && (INF_ESC_CORE_MINI_USE_POWER+0)
    _mini_detail::s_power_fraction = _mini_detail::clamp01(f01);
#else
    (void)f01; // not used in VOLT mode
#endif
}

// Push current normalized bus voltage [0..1] from your control loop.
inline void mini_set_voltage_norm(float v01) {
#if defined(INF_ESC_CORE_MINI_USE_VOLT) && (INF_ESC_CORE_MINI_USE_VOLT+0)
    _mini_detail::s_voltage_norm = _mini_detail::clamp01(v01);
#else
    (void)v01; // not used in POWER mode
#endif
}

// ---------- Tiny linear correction (demo only) ----------
inline float _infesc_mini_linear(float x1, float x2) {
    constexpr float a0 = INF_ESC_CORE_MINI_A0;
    constexpr float a1 = INF_ESC_CORE_MINI_A1;
    constexpr float a2 = INF_ESC_CORE_MINI_A2;
    return a0 + a1 * x1 + a2 * x2;
}

// ---------- Lead function based on selected normalized signal ----------
inline float _infesc_mini_lead_signal01() {
#if defined(INF_ESC_CORE_MINI_USE_VOLT) && (INF_ESC_CORE_MINI_USE_VOLT+0)
    return _mini_detail::s_voltage_norm;
#else
    return _mini_detail::s_power_fraction;
#endif
}

// Piecewise-linear curve:
//  - below THRESH -> constant torque-biased angle (LEAD_LOW, may be negative)
//  - above THRESH -> linear ramp from LEAD at THRESH to LEAD_HIGH at 1.0
inline float _infesc_mini_lead_from_signal(float s01) {
    constexpr float T  = INF_ESC_CORE_MINI_THRESHOLD;
    constexpr float L0 = INF_ESC_CORE_MINI_LEAD_LOW;
    constexpr float L1 = INF_ESC_CORE_MINI_LEAD_HIGH;

    const float s = (s01 < 0.0f) ? 0.0f : (s01 > 1.0f ? 1.0f : s01);

    if (s <= T) return L0;

    const float t = (s - T) / (1.0f - T);
    // Interpolate from boundary at T to L1 at 1.0. Boundary at T equals L0 to
    // keep curve continuous (simple and predictable).
    return L0 + t * (L1 - L0);
}

// Advance callback signature is (rpm)->deg. Here we ignore RPM and use the selected signal.
inline float _infesc_mini_adv_ignoring_rpm(float /*rpm*/) {
    const float s01 = _infesc_mini_lead_signal01();
    return _infesc_mini_lead_from_signal(s01);
}

/**
 * @brief Idempotent installer: safe to call multiple times.
 * Registers mini linear correction and signal-driven advance.
 */
inline void install_mini_angle_once() {
    static bool done = false;
    if (done) return;
    register_correction(&_infesc_mini_linear);
    register_advance(&_infesc_mini_adv_ignoring_rpm);
    done = true;
}

#else

// If mini provider is disabled, provide no-op API to simplify builds.
inline void mini_set_power_fraction(float) {}
inline void mini_set_voltage_norm(float) {}
inline void install_mini_angle_once() {}

#endif // INF_ESC_CORE_ENABLE_MINI_ANGLE

} // namespace inf_esc_core::angle
