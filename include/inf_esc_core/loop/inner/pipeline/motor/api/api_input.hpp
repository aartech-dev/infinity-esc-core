#pragma once
/*
 * @file api_input.hpp
 * @brief Internal unified input API for the motor pipeline (Core).
 *
 * This header provides a stable internal contract for the motor pipeline input.
 * The actual backend is selected at build time by CMake by linking exactly one
 * backend translation unit that provides the required unified C symbols.
 *
 * Forward-only: command is unsigned Q15 [0..32767].
 *
 * [placeholder-version: api_input.hpp v6]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::input {

    using base::u16;
    using base::u32;

    namespace detail {

        extern "C" {

        // Link-time API revision gate for this header contract.
        // Backend TU must define this exact symbol.
        void inf_esc_core_motor_input_api_rev_2() noexcept;

        // Unified motor input lifecycle.
        void inf_esc_core_motor_input_init() noexcept;

        // Normalized command as Q15 in range [0..32767].
        u16 inf_esc_core_motor_input_throttle_q15() noexcept;

        // Backend flags (bitmask), kept as u16 for packed snapshot efficiency.
        u16 inf_esc_core_motor_input_flags() noexcept;

        // Electrical RPM in Q16.16 format (erpm << 16).
        // Backend may return 0 if unavailable.
        u32 inf_esc_core_motor_input_erpm_q16() noexcept;

        } // extern "C"

    } // namespace detail

    inline void init() noexcept {
        // Strong reference to the revision symbol without branches in the hot path.
        void (*volatile rev)() noexcept = &detail::inf_esc_core_motor_input_api_rev_2;
        (void)rev;

        detail::inf_esc_core_motor_input_init();
    }

    inline u16 command_q15() noexcept {
        return detail::inf_esc_core_motor_input_throttle_q15();
    }

    inline u16 flags() noexcept {
        return detail::inf_esc_core_motor_input_flags();
    }

    inline u32 erpm_q16() noexcept {
        return detail::inf_esc_core_motor_input_erpm_q16();
    }

    inline void make_snapshot(inf_esc_core::loop::inner::pipeline::motor::api::InputSnapshot& out) noexcept {
        out.command_q15 = command_q15();
        out.flags = flags();
        out.erpm_q16 = erpm_q16();
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::input
