#pragma once
/*
 * @file safety_detectors.hpp
 * @brief Safety detectors (Core): debounce + hysteresis + platform trips.
 *
 * Detectors run in the inner loop context and publish SafetyEvents.
 * They do not perform I/O and do not call HAL directly.
 *
 * [placeholder-version: safety_detectors.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::safety {

    using base::u16;
    using base::u32;

    /**
     * @brief Update vBUS window detector based on raw ADC value.
     */
    void detector_vbus_update(u16 vbus_raw, u32 timestamp) noexcept;

    /**
     * @brief Detect hardware trip signals (BKIN, gate nFAULT) via platform ABI.
     */
    void detector_hardware_trips(u32 timestamp) noexcept;

} // namespace inf_esc_core::loop::common::safety
