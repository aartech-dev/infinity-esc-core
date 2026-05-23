/**
 * @file safety_events_noop.cpp
 * @brief Noop safety implementation (Core).
 *
 * Provides the unified safety C symbols but does not store events. Used
 * when logging is completely disabled (equivalent to /dev/null). Detectors
 * are still selected into inf_esc_core_safety_obj alongside this TU and
 * still call the platform faults ABI; init pins their rev symbol via
 * detector_reset().
 *
 * [placeholder-version: safety_events_noop.cpp v2]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_safety_events.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>

namespace safety_api = inf_esc_core::loop::common::safety::api;

namespace inf_esc_core::loop::common::safety::api {

    using base::u8;

    u8 events_enabled() noexcept {
        return 0;
    }

} // namespace inf_esc_core::loop::common::safety::api

extern "C" {

void inf_esc_core_safety_api_rev_1() noexcept {}

void inf_esc_core_safety_init() noexcept {
    inf_esc_core::loop::common::safety::detector_reset();
}

void inf_esc_core_safety_publish(
    const safety_api::SafetyEvent* /*event*/) noexcept {}

inf_esc_core::base::u8 inf_esc_core_safety_pop_event(
    safety_api::SafetyEvent* /*out_event*/) noexcept {
    return 0;
}

void inf_esc_core_safety_get_state(
    safety_api::SafetyState* out_state) noexcept {

    if (!out_state) {
        return;
    }
    // SafetyState aggregate-init zeroes all fields; SafetyMode::ok and
    // Severity::info are both backed by 0 so this matches the documented
    // post-init baseline without per-field assignment.
    *out_state = safety_api::SafetyState{};
}

inf_esc_core::base::u8 inf_esc_core_safety_inner_action() noexcept {
    return static_cast<inf_esc_core::base::u8>(safety_api::SafetyAction::allow);
}

void inf_esc_core_safety_inner_commit(inf_esc_core::base::u8 /*applied_action*/) noexcept {}

} // extern "C"

namespace {
// v2.1.0 Phase 3.B registry wrapper.
::inf_esc_core::init_registry::InitStatus
safety_events_noop_init_v2() noexcept {
    inf_esc_core_safety_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2(
    safety_events_noop,
    &safety_events_noop_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);
