/*
* @file input_dshot_rate600.cpp
 * @brief DShot600 motor input backend TU (Core).
 *
 * Rate is fixed to DShot600 by selecting this translation unit at build time.
 * This TU does not implement MCU-specific capture/decoder logic. It depends on
 * a platform-provided DShot600 ABI declared in the corresponding header.
 *
 * This TU provides the unified motor input C symbols consumed by
 * <inf_esc_core/.../motor/api/api_input.hpp>.
 *
 * Missing platform symbols must fail the build at link time.
 *
 * [placeholder-version: input_dshot_rate600.cpp v4]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/input/input_dshot_rate600.hpp>

extern "C" {

// Unified motor input symbols consumed by api_input.hpp.
// Exactly one backend TU must provide these symbols.

void inf_esc_core_motor_input_init() noexcept {
    inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_platform_dshot600_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    // Keep ABI integer-only (Q15) to minimize code size and avoid float in inner loop ABI.
    inf_esc_core::base::u16 v =
        inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_platform_dshot600_throttle_q15();

    // Defensive clamp to Q15 max (platform should already guarantee this).
    if (v > static_cast<inf_esc_core::base::u16>(32767U)) {
        v = static_cast<inf_esc_core::base::u16>(32767U);
    }
    return v;
}

inf_esc_core::base::u32 inf_esc_core_motor_input_flags() noexcept {
    return inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_platform_dshot600_flags();
}

} // extern "C"
