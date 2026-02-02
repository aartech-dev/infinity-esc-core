#pragma once
/*
 * @file api_input.hpp
 * @brief Internal unified input API for the motor pipeline (Core).
 *
 * This header provides a stable internal contract for the motor pipeline input.
 * The actual backend is selected at build time by CMake by linking exactly one
 * backend translation unit that provides the required C symbols.
 *
 * [placeholder-version: api_input.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::input {

    namespace detail {

        extern "C" {

        // These symbols must be provided by the selected input backend TU.
        // Missing symbols must fail the build at link time.
        void inf_esc_core_motor_input_init() noexcept;

        // Normalized throttle as Q15 in range [0..32767].
        inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept;

        // Backend flags (bitmask).
        inf_esc_core::base::u32 inf_esc_core_motor_input_flags() noexcept;
        }

        constexpr inf_esc_core::base::f32 kInvQ15 = 1.0F / 32767.0F;

        inline inf_esc_core::base::f32 clamp01(inf_esc_core::base::f32 v) noexcept {
            if (v < 0.0F) {
                return 0.0F;
            }
            if (v > 1.0F) {
                return 1.0F;
            }
            return v;
        }

    } // namespace detail

    inline void init() noexcept {
        detail::inf_esc_core_motor_input_init();
    }

    inline inf_esc_core::base::f32 throttle_normalized() noexcept {
        const inf_esc_core::base::u16 q15 = detail::inf_esc_core_motor_input_throttle_q15();
        const inf_esc_core::base::f32 v = static_cast<inf_esc_core::base::f32>(q15) * detail::kInvQ15;
        return detail::clamp01(v);
    }

    inline inf_esc_core::base::u32 flags() noexcept {
        return detail::inf_esc_core_motor_input_flags();
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::input
