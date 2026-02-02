#pragma once
/*
 * @file api_motor.hpp
 * @brief Unified motor scheme contract (Core).
 *
 * The inner fast loop calls motor_step() once per tick.
 * Exactly one motor scheme TU must provide the C symbols declared here.
 *
 * [placeholder-version: api_motor.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::motor {

    struct InputSnapshot {
        base::u16 throttle_q15 = 0; // [0..32767]
        base::u16 _reserved0   = 0;
        base::u32 flags        = 0;
    };

    struct SensorsFastSnapshot {
        base::u8  comm_sector = 0;  // [0..5] for 6-step, provided by sensors/observer
        base::u8  _reserved0  = 0;
        base::u16 _reserved1  = 0;
        base::u32 flags       = 0;
    };

    struct ControlSnapshot {
        base::u16 drive_q15 = 0; // [0..32767]
        base::u16 brake_q15 = 0; // [0..32767]
        base::u32 flags     = 0;
    };

    namespace detail {

        extern "C" {

        void inf_esc_core_motor_scheme_init() noexcept;

        void inf_esc_core_motor_scheme_step(
                const InputSnapshot* in,
                const SensorsFastSnapshot* s,
                const ControlSnapshot* c,
                api::ActuationFrame* out) noexcept;

        } // extern "C"

    } // namespace detail

    inline void init() noexcept {
        detail::inf_esc_core_motor_scheme_init();
    }

    inline void step(
            const InputSnapshot& in,
            const SensorsFastSnapshot& s,
            const ControlSnapshot& c,
            api::ActuationFrame& out) noexcept {
        detail::inf_esc_core_motor_scheme_step(&in, &s, &c, &out);
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::motor
