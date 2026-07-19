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
     *
     * @param vbus_raw   Raw ADC sample (platform-normalised units).
     * @param adc_flags  AdcInputSnapshot::flags from the same snapshot;
     *                   when kAdcFlagVbusUnavailable is set the board has
     *                   no ADC vbus channel and the detector skips the
     *                   range/under/over checks (the input value is
     *                   guaranteed to be a sentinel zero, not a real
     *                   measurement).
     * @param timestamp  Inner-loop tick counter for the event record.
     */
    void detector_vbus_update(u16 vbus_raw, u16 adc_flags, u32 timestamp) noexcept;

    /**
     * @brief Detect hardware trip signals (BKIN, gate nFAULT) via platform ABI.
     */
    void detector_hardware_trips(u32 timestamp) noexcept;

    // Host-link interlock: forces the motor to a safe stop (publishes a fatal
    // safety event → cutoff) while the host-link / update-tune channel is
    // present — either the board host-link probe reports it, or an update/tune
    // request set the active flag via inf_esc_core_safety_set_host_link_active.
    // Edge-triggered like the hardware-trip detector.
    void detector_host_link(u32 timestamp) noexcept;

} // namespace inf_esc_core::loop::common::safety
