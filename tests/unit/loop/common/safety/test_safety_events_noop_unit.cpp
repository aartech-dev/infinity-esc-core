/**
 * @file test_safety_events_noop_unit.cpp
 * @brief Unit tests for the noop safety backend (Core).
 *
 * Verifies the /dev/null behaviour: events_enabled returns 0, publish drops
 * silently, pop_event always returns 0, get_state always reports the ok
 * baseline, inner_action stays at allow.
 *
 * Built only when INF_ESC_CORE_SAFETY_BACKEND=noop. Skipped (compiled out)
 * otherwise so the same source tree can host both backend matrices without
 * the tests fighting each other.
 *
 * [placeholder-version: test_safety_events_noop_unit.cpp v1]
 */

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_safety_events.hpp>
#include <support/inf_test_runner.hpp>

namespace s = inf_esc_core::loop::common::safety::api;

#if defined(INF_ESC_TEST_SAFETY_BACKEND_NOOP)

namespace {

    void backend_is_noop() {
        INF_TEST_CASE("backend_is_noop");
        INF_TEST_REQUIRE_EQ(s::events_enabled(), 0u);
    }

    void publish_is_silently_dropped() {
        INF_TEST_CASE("publish_is_silently_dropped");
        s::init();
        s::publish_event(0xAAAA, s::Severity::fatal, s::EventSource::motor,
                         123u, 456u);
        s::SafetyEvent out{};
        INF_TEST_REQUIRE_EQ(s::pop_event(out), 0u);
    }

    void state_remains_ok_baseline() {
        INF_TEST_CASE("state_remains_ok_baseline");
        s::init();
        // Even after publishing fatal events, noop never escalates the latch.
        s::publish_event(0x1, s::Severity::fatal, s::EventSource::system,
                         1u, 0u);
        s::SafetyState st{};
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::ok);
        INF_TEST_REQUIRE_EQ(st.last_code, 0u);
        INF_TEST_REQUIRE_EQ(st.last_timestamp, 0u);
        INF_TEST_REQUIRE(s::inner_action() == s::SafetyAction::allow);
    }

    void null_guards_do_not_crash() {
        INF_TEST_CASE("null_guards_do_not_crash");
        s::init();
        s::detail::inf_esc_core_safety_publish(nullptr);
        INF_TEST_REQUIRE_EQ(s::detail::inf_esc_core_safety_pop_event(nullptr), 0u);
        s::detail::inf_esc_core_safety_get_state(nullptr);
        INF_TEST_REQUIRE(true);
    }

} // namespace

int main() {
    backend_is_noop();
    publish_is_silently_dropped();
    state_remains_ok_baseline();
    null_guards_do_not_crash();
    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    // Backend is not noop in this build; the test self-passes so CI does
    // not need a separate include filter.
    return 0;
}

#endif
