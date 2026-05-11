#pragma once
/**
 * @file mock_hal_watchdog.hpp
 * @brief Test-side mock for the platform watchdog HAL ABI.
 *
 * Records the most recent stored SafetyEvent / SafetyState so tests can
 * assert that the outer-loop watchdog sink forwarded the right record to
 * the platform.
 *
 * [placeholder-version: mock_hal_watchdog.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>

namespace inf_test::mock_hal_watchdog {

    using SafetyEvent = inf_esc_core::loop::common::safety::api::SafetyEvent;
    using SafetyState = inf_esc_core::loop::common::safety::api::SafetyState;

    void reset() noexcept;

    inf_esc_core::base::u32 init_call_count() noexcept;
    inf_esc_core::base::u32 store_event_call_count() noexcept;
    inf_esc_core::base::u32 store_state_call_count() noexcept;

    const SafetyEvent& last_event() noexcept;
    const SafetyState& last_state() noexcept;

} // namespace inf_test::mock_hal_watchdog
