#pragma once
/*
 * @file api_control.hpp
 * @brief Control concepts for the motor pipeline (Core).
 *
 * Control prepares drive/brake magnitudes and constraint flags for the motor scheme.
 * Parameter commits happen at the inner loop commit point.
 *
 * [placeholder-version: api_control.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::control {

    struct ControlLawOutput {
        base::u16 drive_q15 = 0; // [0..32767]
        base::u16 brake_q15 = 0; // [0..32767]
        base::u32 flags     = 0;
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::control
