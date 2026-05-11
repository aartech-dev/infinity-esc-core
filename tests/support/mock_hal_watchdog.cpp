/**
 * @file mock_hal_watchdog.cpp
 * @brief Implementation of the test-side platform watchdog HAL mock.
 *
 * Records call counts and the most recent SafetyEvent / SafetyState
 * forwarded by the Core watchdog sink. Pins the rev_1 symbol so the
 * production rev gate resolves at link time.
 *
 * [placeholder-version: mock_hal_watchdog.cpp v1]
 */

#include <support/mock_hal_watchdog.hpp>

namespace {
    inf_esc_core::base::u32 g_init_calls = 0;
    inf_esc_core::base::u32 g_store_event_calls = 0;
    inf_esc_core::base::u32 g_store_state_calls = 0;
    inf_test::mock_hal_watchdog::SafetyEvent g_last_event{};
    inf_test::mock_hal_watchdog::SafetyState g_last_state{};
}

namespace inf_test::mock_hal_watchdog {

    void reset() noexcept {
        g_init_calls = 0;
        g_store_event_calls = 0;
        g_store_state_calls = 0;
        g_last_event = SafetyEvent{};
        g_last_state = SafetyState{};
    }

    inf_esc_core::base::u32 init_call_count() noexcept {
        return g_init_calls;
    }

    inf_esc_core::base::u32 store_event_call_count() noexcept {
        return g_store_event_calls;
    }

    inf_esc_core::base::u32 store_state_call_count() noexcept {
        return g_store_state_calls;
    }

    const SafetyEvent& last_event() noexcept {
        return g_last_event;
    }

    const SafetyState& last_state() noexcept {
        return g_last_state;
    }

} // namespace inf_test::mock_hal_watchdog

extern "C" {

void inf_esc_core_hal_watchdog_api_rev_1() noexcept {}

void inf_esc_core_hal_watchdog_init() noexcept {
    ++g_init_calls;
}

void inf_esc_core_hal_watchdog_store_event(
    const inf_test::mock_hal_watchdog::SafetyEvent* e) noexcept
{
    ++g_store_event_calls;
    if (e != nullptr) {
        g_last_event = *e;
    }
}

void inf_esc_core_hal_watchdog_store_state(
    const inf_test::mock_hal_watchdog::SafetyState* s) noexcept
{
    ++g_store_state_calls;
    if (s != nullptr) {
        g_last_state = *s;
    }
}

} // extern "C"
