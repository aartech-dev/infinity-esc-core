#pragma once
/*
 * @file api_input.hpp
 * @brief Internal unified input API for the motor pipeline (Core).
 *
 * This header provides a stable internal contract for the motor pipeline input.
 * The actual backend is selected at build time by CMake by linking exactly one
 * backend translation unit that provides the required C symbols.
 *
 * The Core motor pipeline is forward-only: the command is unsigned Q15 [0..32767].
 *
 * [placeholder-version: api_input.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::input {

    namespace detail {

        extern "C" {

        // These symbols must be provided by the selected input backend TU.
        // Missing symbols must fail the build at link time.
        void inf_esc_core_motor_input_init() noexcept;

        // Normalized command as Q15 in range [0..32767].
        inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept;

        // Backend flags (bitmask).
        inf_esc_core::base::u32 inf_esc_core_motor_input_flags() noexcept;

        } // extern "C"

    } // namespace detail

    inline void init() noexcept {
        detail::inf_esc_core_motor_input_init();
    }

    inline inf_esc_core::base::u16 command_q15() noexcept {
        return detail::inf_esc_core_motor_input_throttle_q15();
    }

    inline inf_esc_core::base::u32 flags() noexcept {
        return detail::inf_esc_core_motor_input_flags();
    }

    inline void make_snapshot(inf_esc_core::loop::inner::pipeline::motor::api::InputSnapshot& out) noexcept {
        out.command_q15 = command_q15();
        out.reserved0 = 0;
        out.flags = flags();
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::input
