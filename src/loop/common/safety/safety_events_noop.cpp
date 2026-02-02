/*
* @file safety_events_noop.cpp
 * @brief Noop safety implementation (Core).
 *
 * Provides the unified safety C symbols but does not store events.
 * Used when logging is completely disabled (equivalent to /dev/null).
 *
 * [placeholder-version: safety_events_noop.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_safety_events.hpp>

namespace inf_esc_core::loop::common::safety::api {

    using base::u8;

    u8 events_enabled() noexcept {
        return 0;
    }

} // namespace inf_esc_core::loop::common::safety::api

extern "C" {

void inf_esc_core_safety_api_rev_1() noexcept {}

void inf_esc_core_safety_init() noexcept {}

void inf_esc_core_safety_publish(
    const inf_esc_core::loop::common::safety::api::SafetyEvent* /*event*/) noexcept {}

inf_esc_core::base::u8 inf_esc_core_safety_pop_event(
    inf_esc_core::loop::common::safety::api::SafetyEvent* /*out_event*/) noexcept {
    return 0;
}

void inf_esc_core_safety_get_state(
    inf_esc_core::loop::common::safety::api::SafetyState* out_state) noexcept {

    if (!out_state) {
        return;
    }

    inf_esc_core::loop::common::safety::api::SafetyState s{};
    s.active_faults = 0;
    s.mode = inf_esc_core::loop::common::safety::api::SafetyMode::ok;
    s.last_severity = static_cast<inf_esc_core::base::u8>(inf_esc_core::loop::common::safety::api::Severity::info);
    s.last_code = 0;
    s.last_timestamp = 0;
    *out_state = s;
}

inf_esc_core::base::u8 inf_esc_core_safety_inner_action() noexcept {
    return static_cast<inf_esc_core::base::u8>(inf_esc_core::loop::common::safety::api::SafetyAction::allow);
}

void inf_esc_core_safety_inner_commit(inf_esc_core::base::u8 /*applied_action*/) noexcept {}

} // extern "C"
