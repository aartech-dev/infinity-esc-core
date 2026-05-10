/**
 * @file apply_actuation_platform.cpp
 * @brief Default MCU apply-actuation backend TU (Core).
 *
 * The unified Core apply-actuation entry forwards to the legacy board HAL
 * symbol implemented by public board repos. The HAL-side rev_1 symbol is
 * pinned at link time on the first call so a missing or mismatched board
 * HAL fails to link instead of producing UB at runtime.
 *
 * Concurrency: single producer (inner-loop). The s_pinned latch is set
 * exactly once per program run; the per-tick cost after that is one
 * compare and branch.
 *
 * [placeholder-version: apply_actuation_platform.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;

extern "C" {

void inf_esc_core_apply_actuation_api_rev_1() noexcept {}

void inf_esc_core_apply_actuation(
    const inner_api::motor_api::ActuationFrame* frame) noexcept {
    // Pin the platform HAL rev_1 symbol on the first call so the link
    // fails early if the board HAL is missing or mismatched. The branch
    // resolves to a single store after the first tick.
    static bool s_pinned = false;
    if (!s_pinned) {
        inner_api::inf_esc_core_hal_apply_actuation_api_rev_1();
        s_pinned = true;
    }

    if (!frame) {
        return;
    }
    inner_api::inf_esc_core_hal_apply_actuation(frame);
}

} // extern "C"
