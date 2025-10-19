#pragma once
/**
 * @file svpwm.hpp
 * @brief Space Vector PWM (SVPWM) modulation utilities + DC-bus saturation.
 *
 * Duties are returned in normalized range [-1..+1] to match hal::write_pwm().
 */

#include <cstdint>
#include <cstddef>

namespace infinity_esc_core {

/**
 * Compute 3-phase normalized duties (range [-1..+1]) from an alpha-beta vector.
 * Pure modulation — does NOT enforce linear SVPWM region; see saturated variants.
 */
void svpwm_modulate(float v_alpha, float v_beta, float vbus,
                    float& out_da, float& out_db, float& out_dc);

/** Convenience: compute duties via SVPWM and write them to HAL immediately. */
void svpwm_apply(float v_alpha, float v_beta, float vbus);

/**
 * Linearity limiter for SVPWM: clamps |Vref| to <= Vbus/sqrt(3).
 *
 * @param inout_alpha   Alpha component [V] (will be scaled in place if needed)
 * @param inout_beta    Beta component [V]  (will be scaled in place if needed)
 * @param vbus          DC-link voltage [V] (must be > 0)
 * @param out_scale     Optional: returns applied scaling factor (<= 1.0f). If no
 *                      limiting was necessary, this will be 1.0f. If vbus <= 0,
 *                      this returns 0 and zeroes the vector.
 *
 * Notes:
 * - This keeps the vector angle intact and scales magnitude only.
 * - Caller should pass the same vbus used for modulation.
 */
void svpwm_limit_linear(float& inout_alpha, float& inout_beta, float vbus,
                        float* out_scale = nullptr);

/**
 * Saturated SVPWM modulation:
 *  - Applies svpwm_limit_linear() first, then svpwm_modulate().
 *  - Returns duties and the applied scale (<= 1.0f).
 */
void svpwm_modulate_saturated(float v_alpha, float v_beta, float vbus,
                              float& out_da, float& out_db, float& out_dc,
                              float* out_scale = nullptr);

/** Convenience: saturated modulation + immediate HAL write. */
void svpwm_apply_saturated(float v_alpha, float v_beta, float vbus,
                           float* out_scale = nullptr);

} // namespace infinity_esc_core
