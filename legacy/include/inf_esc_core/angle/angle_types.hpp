#pragma once
/*
 * include/inf_esc_core/angle/angle_types.hpp
 * [placeholder-version: angle_types.hpp v2]
 *
 * Core is HAL/RTOS-free and contains no algorithmic models here.
 * Engine supplies implementations.
 */

#include <cstdint>

namespace inf_esc_core::angle {

/** Marker for model kind if Engine wants to expose it to diagnostics. */
enum class ModelKind : std::uint8_t {
    None   = 0,
    Linear = 1,     // implemented in Engine
    Lut2D  = 2      // implemented in Engine
};

} // namespace inf_esc_core::angle
