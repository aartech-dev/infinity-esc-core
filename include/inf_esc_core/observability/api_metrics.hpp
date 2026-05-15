#pragma once
/**
 * @file api_metrics.hpp
 * @brief Realtime tick-phase metric ABI (TickPhaseMetrics, ADR 0004).
 *
 * Three tier-implementations share one C ABI; the active TU is chosen
 * at the CMake bridge layer by the board's `metrics:*` capability atom:
 *
 *   - `metrics:minmax`     ~80 B per board. Spark + Remora-class. Per-phase
 *                          running min / max / sum + monotonic overrun
 *                          counter. P99 NOT available (returns -ENOTSUP).
 *   - `metrics:histogram`  ~3.5 KB. Echo + Nova. HDR-histogram per phase
 *                          (256 buckets x u16). P99 computed by scanning
 *                          buckets. No time-ordering — distribution only.
 *   - `metrics:hybrid`     ~7 KB. Pulse + Ultra. 256-tick recent ring +
 *                          HDR-histogram. P99 + recent samples both
 *                          available; suitable for jitter inspection.
 *
 * One DWT-CYCCNT measurement per tick boundary feeds four consumers
 * (BudgetPolicy, SafetyDetector, MotorTraceSample, CI/bench). The
 * record path is lock-free, drop-on-overflow, and WCET-bounded —
 * inner-loop priority 1 invariants from realtime_safety.contract apply
 * verbatim.
 *
 * Phase ids are wire-stable. The seven phases mirror the inner-loop
 * pipeline tap points; bumping requires an envelope-rev increment.
 *
 * [placeholder-version: api_metrics.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

#if defined(__has_include)
#  if __has_include(<atomic>)
#    include <atomic>
#    define INF_ESC_METRICS_HAVE_STD_ATOMIC 1
#  endif
#endif

namespace inf_esc_core::observability::metrics::api {

using base::u8;
using base::u16;
using base::u32;
using base::i32;

/**
 * @brief Pipeline phase identifiers.
 *
 * Wire-stable. Bumping any value forces a metrics ABI revision bump.
 * kPhaseCount is the array length; it is NOT a valid phase id.
 */
enum : u8 {
    kPhaseInput      = 0u, ///< Input layer (PWM / DSHOT / CAN decode).
    kPhaseControl    = 1u, ///< Control layer (current limit / PI / torque shape).
    kPhaseObserver   = 2u, ///< Observer / sensors update.
    kPhaseModulation = 3u, ///< Modulation (SVPWM / duty emit).
    kPhaseCurrent    = 4u, ///< Current sense / ADC read.
    kPhaseSafety     = 5u, ///< Safety event check + apply.
    kPhaseTrace      = 6u, ///< Trace + telemetry publish.
    kPhaseCount      = 7u  ///< Number of phases; not a real id.
};

/**
 * @brief Error-code-style return values for `read_p99` on tiers that
 *        do not support percentile readout.
 */
enum : i32 {
    kReadOk       = 0,
    kReadNotSupported = -1, ///< Returned by minmax tier.
    kReadInvalid      = -2  ///< Phase id out of range or buffer null.
};

/**
 * @brief Tier identifier exposed by `read_active_tier`.
 *
 * Lets test harnesses / CLI confirm which back end is linked without
 * inspecting build flags.
 */
enum : u8 {
    kTierMinmax    = 0u,
    kTierHistogram = 1u,
    kTierHybrid    = 2u
};

} // namespace inf_esc_core::observability::metrics::api

// -----------------------------------------------------------------------
// C-linkage ABI at global scope. Every tier TU implements the same
// symbol set so the CMake bridge can swap them by linking exactly one
// implementation.
// -----------------------------------------------------------------------

extern "C" {

/**
 * @brief Linker-pinned revision gate for the metrics ABI.
 *
 * Tools take the address through a volatile function pointer at init.
 */
void inf_esc_core_metrics_api_rev_1() noexcept;

/**
 * @brief Active tier identifier.
 *
 * @return One of kTierMinmax / kTierHistogram / kTierHybrid.
 */
inf_esc_core::base::u8 inf_esc_core_metrics_active_tier() noexcept;

/**
 * @brief Record one phase cycle count.
 *
 * Inner-loop fast path. Implementation MUST fit the
 * `log:emit_wcet_*` budget of the active board; the WCET CI gate
 * enforces this against arm-none-eabi-objdump.
 *
 * @param phase_id One of kPhase* (kPhaseCount and higher are ignored).
 * @param cycles   DWT-CYCCNT delta for the phase.
 */
void inf_esc_core_metrics_record_tick_phase(
    inf_esc_core::base::u8 phase_id,
    inf_esc_core::base::u32 cycles) noexcept;

/**
 * @brief Read per-phase min and max cycles seen since the last reset.
 *
 * @param phase_id One of kPhase*.
 * @param out_min  Caller-owned; receives the running min.
 * @param out_max  Caller-owned; receives the running max.
 * @retval kReadOk      Outputs populated.
 * @retval kReadInvalid Phase id out of range or any output pointer null.
 */
inf_esc_core::base::i32 inf_esc_core_metrics_read_minmax(
    inf_esc_core::base::u8 phase_id,
    inf_esc_core::base::u32* out_min,
    inf_esc_core::base::u32* out_max) noexcept;

/**
 * @brief Read P99 cycle count for one phase.
 *
 * Available on histogram + hybrid tiers; minmax tier returns
 * kReadNotSupported so callers can detect the missing percentile
 * without fabricating a value.
 *
 * @param phase_id    One of kPhase*.
 * @param out_cycles  Caller-owned; receives the P99 cycle count when
 *                    the call succeeds.
 * @retval kReadOk           Outputs populated.
 * @retval kReadNotSupported Tier is minmax (P99 cannot be computed).
 * @retval kReadInvalid      Phase id out of range or out_cycles null.
 */
inf_esc_core::base::i32 inf_esc_core_metrics_read_p99(
    inf_esc_core::base::u8 phase_id,
    inf_esc_core::base::u32* out_cycles) noexcept;

/**
 * @brief Read the miss-rate-per-1024 byte for the MotorTraceSample.
 *
 * Available on every tier. Derived from the per-tick overrun counter
 * relative to the last 1024 ticks.
 *
 * @return Miss-rate in records per 1024 ticks, clamped to 0..255.
 */
inf_esc_core::base::u8 inf_esc_core_metrics_miss_rate_per_1024() noexcept;

/**
 * @brief Reset per-phase counters / histograms / recent rings.
 *
 * Cold path. Intended for boot and for the validator side after a
 * sentinel run pulls a snapshot. Inner loop never calls this.
 */
void inf_esc_core_metrics_reset() noexcept;

/**
 * @brief Record one tick miss for budget-detector accounting.
 *
 * Separate entry so the budget detector (api_inner_tick_budget.hpp,
 * landing in R2) can advance the overrun + miss-rate counters
 * without recording any phase cycles.
 */
void inf_esc_core_metrics_record_tick_miss() noexcept;

} // extern "C"
