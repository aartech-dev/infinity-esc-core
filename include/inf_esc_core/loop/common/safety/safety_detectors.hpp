#pragma once
/**
 * @file safety_detectors.hpp
 * @brief Safety detectors (Core): debounce + hysteresis + platform trips.
 *
 * Detectors run in the inner loop context and publish SafetyEvents.
 * They do not perform I/O and do not call HAL directly except via the
 * platform ABI declared in api_platform_faults.hpp.
 *
 * Concurrency: single producer (inner loop). Detector counters are TU-local
 * static state and must be reset together with the safety latch via
 * detector_reset() at init time and on recovery.
 *
 * [placeholder-version: safety_detectors.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::safety {

    using base::u16;
    using base::u32;

    /**
     * @brief Reset all detector debounce counters to a defined zero baseline.
     *
     * Called by the safety backend's init path so that re-init (recovery,
     * tests) cannot leak previously accumulated debounce state into the
     * first post-init tick.
     */
    void detector_reset() noexcept;

    /**
     * @brief Update vBUS window detector based on raw ADC value.
     */
    void detector_vbus_update(u16 vbus_raw, u32 timestamp) noexcept;

    /**
     * @brief Detect hardware trip signals (BKIN, gate nFAULT) via platform ABI.
     */
    void detector_hardware_trips(u32 timestamp) noexcept;

} // namespace inf_esc_core::loop::common::safety
