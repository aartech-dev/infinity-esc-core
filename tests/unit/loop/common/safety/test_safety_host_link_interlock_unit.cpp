/*
 * @file test_safety_host_link_interlock_unit.cpp
 * @brief Host test — host-link safety interlock.
 *
 * detector_host_link forces the motor to a safe stop (fatal event ->
 * SafetyMode::cutoff) while the host-link / update-tune channel is present:
 * either an update/tune request set the active flag, or the board host-link
 * probe reports it. Request-gated safe-stop is mandatory. Edge-triggered like
 * the hardware-trip detector.
 *
 * [placeholder-version: test_safety_host_link_interlock_unit.cpp v1]
 */

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_hal_faults.hpp>

namespace s = inf_esc_core::loop::common::safety::api;
namespace sd = inf_esc_core::loop::common::safety;

extern "C" void inf_esc_core_safety_set_host_link_active(inf_esc_core::base::u8) noexcept;

#if defined(INF_ESC_TEST_SAFETY_BACKEND_ENABLED)

namespace {

unsigned drain_count_code(s::u16 wanted) noexcept {
    unsigned n = 0;
    s::SafetyEvent e{};
    while (s::pop_event(e) == 1u) {
        if (e.code == wanted) {
            ++n;
        }
    }
    return n;
}

// Request-gated (mandatory): an update/tune request forces cutoff before the
// request is honoured, latching the motor into a safe stop.
void request_forces_cutoff() {
    INF_TEST_CASE("host_link_request_forces_cutoff");
    s::init();
    sd::detector_reset();
    inf_esc_core_safety_set_host_link_active(1u);
    sd::detector_host_link(1u);
    s::SafetyEvent ev{};
    unsigned found = 0u;
    while (s::pop_event(ev) == 1u) {
        if (ev.code == 0x0006u) {
            found = 1u;
            INF_TEST_REQUIRE(ev.severity == s::Severity::fatal);
        }
    }
    INF_TEST_REQUIRE_EQ(found, 1u);
    INF_TEST_REQUIRE(s::inner_action() == s::SafetyAction::cutoff);
    inf_esc_core_safety_set_host_link_active(0u);
}

// Idle host link (no request, board probe returns 0 via the weak default):
// no event, motor free to run.
void idle_does_not_trip() {
    INF_TEST_CASE("host_link_idle_does_not_trip");
    s::init();
    sd::detector_reset();
    inf_esc_core_safety_set_host_link_active(0u);
    sd::detector_host_link(1u);
    INF_TEST_REQUIRE_EQ(drain_count_code(0x0006u), 0u);
}

// Edge-triggered: one event across repeated ticks while active.
void edge_publishes_once() {
    INF_TEST_CASE("host_link_edge_publishes_once");
    s::init();
    sd::detector_reset();
    inf_esc_core_safety_set_host_link_active(1u);
    sd::detector_host_link(1u);
    sd::detector_host_link(2u);
    sd::detector_host_link(3u);
    INF_TEST_REQUIRE_EQ(drain_count_code(0x0006u), 1u);
    inf_esc_core_safety_set_host_link_active(0u);
}

}  // namespace

int main() {
    request_forces_cutoff();
    idle_does_not_trip();
    edge_publishes_once();
    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    return 0;
}

#endif
