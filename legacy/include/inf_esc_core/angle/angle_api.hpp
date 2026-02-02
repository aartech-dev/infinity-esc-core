#pragma once
/*
 * include/inf_esc_core/angle/angle_api.hpp
 * [placeholder-version: angle_api.hpp v2]
 *
 * Core-facing, HAL-free API for sensorless angle correction and dynamic advance.
 * Core-ships-ONLY stubs + registration hooks. Engine (or "mini provider")
 * supplies implementations and installs them at startup.
 *
 * Thread-safety: intended to be configured once at startup (before control loop).
 * No dynamic allocation. Function pointers are stored in internal statics.
 */

#include <cstdint>
#include <cstddef>

namespace inf_esc_core::angle {

// ---------------------------------------------------------
// Function pointer types installed by Engine or Mini provider
// ---------------------------------------------------------

/**
 * @brief Correction function type.
 * @param x1 First normalized input  (Engine defines the meaning; e.g., current)
 * @param x2 Second normalized input (Engine defines the meaning; e.g., speed)
 * @return Correction delta in same units as the caller's angle (deg/rad).
 */
using correction_fn_t = float(*)(float x1, float x2);

/**
 * @brief Advance (lead/lag) function type.
 * @param rpm Electrical or mechanical RPM (Engine defines convention)
 * @return Lead angle in degrees (positive = lead, negative = lag).
 */
using advance_fn_t = float(*)(float rpm);

// ---------------------------------------------------------
// Internal slots
// ---------------------------------------------------------

inline correction_fn_t& _infesc_get_corr_slot() {
    static correction_fn_t s_fn = nullptr;
    return s_fn;
}
inline advance_fn_t& _infesc_get_adv_slot() {
    static advance_fn_t s_fn = nullptr;
    return s_fn;
}

// ---------------------------------------------------------
// Registration hooks (public)
// ---------------------------------------------------------

/** @brief Install the correction function. Passing nullptr uninstalls it. */
inline void register_correction(correction_fn_t fn) { _infesc_get_corr_slot() = fn; }

/** @brief Install the advance function. Passing nullptr uninstalls it. */
inline void register_advance(advance_fn_t fn) { _infesc_get_adv_slot() = fn; }

// ---------------------------------------------------------
// Query helpers (optional diagnostics)
// ---------------------------------------------------------

/** @brief Return whether a correction function is installed. */
inline bool has_correction() { return _infesc_get_corr_slot() != nullptr; }

/** @brief Return whether an advance function is installed. */
inline bool has_advance() { return _infesc_get_adv_slot() != nullptr; }

// ---------------------------------------------------------
// Evaluation wrappers (safe defaults when nothing installed)
// ---------------------------------------------------------

/**
 * @brief Evaluate correction. Returns 0.0f if no model is installed.
 */
inline float eval_correction(float x1, float x2) noexcept {
    if (auto* fn = _infesc_get_corr_slot(); fn) { return fn(x1, x2); }
    return 0.0f;
}

/**
 * @brief Apply dynamic advance to angle_est (deg). If no advance function exists,
 *        returns angle_est unchanged.
 */
inline float apply_advance_deg(float angle_est_deg, float rpm) noexcept {
    if (auto* fn = _infesc_get_adv_slot(); fn) { return angle_est_deg + fn(rpm); }
    return angle_est_deg;
}

} // namespace inf_esc_core::angle
