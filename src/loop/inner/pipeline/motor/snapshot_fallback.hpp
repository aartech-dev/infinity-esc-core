#pragma once
/**
 * @file snapshot_fallback.hpp
 * @brief Last-good-snapshot fallback policy (Task #34, drone safety).
 *
 * When `make_snapshot()` returns a snapshot flagged as broken/unknown,
 * the inner loop reuses the previous good snapshot for up to
 * `max_stale_ticks` consecutive ticks. After the budget, the caller
 * MUST trip to cutoff and emit a fail-safe frame — better to brake
 * the motor than to fly with stale data.
 *
 * The state struct + policy function live in their own header so
 * unit tests can exercise the policy without pulling
 * motor_pipeline.cpp's full dependency graph (control_update,
 * apply_actuation, commutation, modulation, trace…). motor_pipeline
 * owns one file-scope instance and feeds every per-tick snapshot
 * through `snapshot_fallback_apply`.
 *
 * Single-producer (the inner-loop tick). No synchronisation.
 *
 * [placeholder-version: snapshot_fallback.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::detail {

using namespace inf_esc_core::base;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;

// Safety-event codes for snapshot-fallback transitions. Reserved
// range 0x3400..0x34FF for snapshot-quality events.
inline constexpr u16 kSafetyEventSnapshotFallback      = 0x3401u;
inline constexpr u16 kSafetyEventSnapshotStaleExceeded = 0x3402u;
inline constexpr u16 kSafetyEventSnapshotRecovered     = 0x3403u;

// Fallback state. motor_pipeline owns one file-scope instance.
// Resettable for fault recovery / host-test reuse.
struct SnapshotFallbackState {
    motor_api::PipelineStateSnapshot last_good{};
    u32  age_ticks      = 0u;
    bool valid          = false;
    bool in_fallback    = false;
    bool stale_exceeded = false;
};

// Quality-check: aggressive policy — any non-zero flag in any
// sub-snapshot means a producer flagged the source as broken /
// unknown. AdcInputSnapshot's flags has documented bits
// (kAdcFlag*Unavailable); InputSnapshot and SensorsSnapshot reserve
// the field for producer-defined quality bits — producers must keep
// flags == 0 on the happy path.
inline bool snapshot_quality_bad(
    const motor_api::PipelineStateSnapshot& st) noexcept {
    return (st.adc.flags     != 0u) ||
           (st.sensors.flags != 0u) ||
           (st.input.flags   != 0u);
}

/**
 * @brief Apply the last-good fallback policy to a fresh snapshot.
 *
 * @param state            Persistent fallback state (file-scope in
 *                         motor_pipeline; per-test in host tests).
 * @param st               Fresh snapshot from make_snapshot. On a
 *                         bad-quality tick where the budget allows
 *                         fallback, this is overwritten with the
 *                         saved last-good snapshot.
 * @param max_stale_ticks  Budget — how many consecutive bad ticks
 *                         the loop tolerates by reusing last-good.
 *                         Beyond this, return false (caller cuts off).
 *
 * @return true if the caller should continue with `st`; false if the
 *         caller must emit a cutoff frame (budget exceeded, no good
 *         snapshot ever recorded, etc.).
 *
 * Side effects: publishes safety events on fallback start, recovery,
 * and stale-budget-exceeded. Each event fires once per episode (edge-
 * detected) so a long fallback episode does not flood the event ring.
 */
inline bool snapshot_fallback_apply(
    SnapshotFallbackState& state,
    motor_api::PipelineStateSnapshot& st,
    u32 max_stale_ticks) noexcept {
    if (snapshot_quality_bad(st)) {
        if (state.valid && state.age_ticks < max_stale_ticks) {
            st = state.last_good;
            ++state.age_ticks;
            if (!state.in_fallback) {
                safety_api::publish_event(
                    kSafetyEventSnapshotFallback,
                    safety_api::Severity::warning,
                    safety_api::EventSource::system,
                    /* timestamp */ 0u,
                    /* context   */ state.age_ticks);
                state.in_fallback = true;
            }
            return true;
        }
        if (!state.stale_exceeded) {
            safety_api::publish_event(
                kSafetyEventSnapshotStaleExceeded,
                safety_api::Severity::fatal,
                safety_api::EventSource::system,
                /* timestamp */ 0u,
                /* context   */ state.age_ticks);
            state.stale_exceeded = true;
        }
        return false;
    }

    // Happy path.
    if (state.in_fallback) {
        safety_api::publish_event(
            kSafetyEventSnapshotRecovered,
            safety_api::Severity::info,
            safety_api::EventSource::system,
            /* timestamp */ 0u,
            /* context   */ state.age_ticks);
    }
    state.last_good       = st;
    state.age_ticks       = 0u;
    state.valid           = true;
    state.in_fallback     = false;
    state.stale_exceeded  = false;
    return true;
}

}  // namespace inf_esc_core::loop::inner::pipeline::motor::detail
