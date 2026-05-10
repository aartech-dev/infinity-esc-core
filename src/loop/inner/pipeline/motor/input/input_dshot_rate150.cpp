/**
 * @file input_dshot_rate150.cpp
 * @brief DShot150 motor input backend TU (Core, unified motor input contract).
 *
 * Provides the unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform DShot150 HAL declared in
 * input_dshot_rate150.hpp. Rate is fixed to DShot150 by selecting this TU
 * at build time; the platform TU in the board/MCU repo implements the
 * actual decoder.
 *
 * Concurrency: single producer (inner loop). The unified accessors are
 * read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * [placeholder-version: input_dshot_rate150.cpp v8]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_dshot_rate150.hpp>

namespace dshot_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {}

void inf_esc_core_motor_input_init() noexcept {
    // Linker-pinned revision gate for the platform DShot150 HAL: invoking
    // the noexcept rev_1 symbol forces it to be required at link time even
    // with aggressive LTO/DCE. A missing or mismatched HAL fails to link
    // instead of producing UB at runtime.
    dshot_detail::inf_esc_core_hal_dshot150_api_rev_1();

    dshot_detail::inf_esc_core_hal_dshot150_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot150_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot150_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // Forward DShot input does not produce an electrical RPM estimate
    // (would require a bidirectional decoder). Downstream code reads
    // ERPM from the sensor pipeline; api_input.hpp documents 0 as the
    // "unavailable" sentinel.
    return 0u;
}

} // extern "C"
