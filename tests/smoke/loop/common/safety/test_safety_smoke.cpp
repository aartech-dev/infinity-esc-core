/**
 * @file test_safety_smoke.cpp
 * @brief Smoke test for the safety subsystem (Core).
 *
 * Cycles init -> publish -> pop -> get_state -> inner_action many times to
 * catch regressions that produce outright crashes, infinite loops, or ABI
 * mismatches without inspecting field-level semantics (the unit suite owns
 * those). Mode at end is whatever the highest published severity dictates.
 *
 * [placeholder-version: test_safety_smoke.cpp v1]
 */

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <support/inf_test_runner.hpp>

namespace s = inf_esc_core::loop::common::safety::api;

int main() {
    INF_TEST_CASE("safety_smoke");

    s::init();

    constexpr unsigned kCycles = 4096u;
    for (unsigned i = 0; i < kCycles; ++i) {
        s::Severity sev = s::Severity::info;
        if ((i % 256u) == 0u) {
            sev = s::Severity::warning;
        }
        s::publish_event(static_cast<s::u16>(i & 0xFFFFu),
                         sev,
                         s::EventSource::system,
                         i,
                         0u);
        s::SafetyEvent out{};
        // Drain opportunistically; pop_event returning 0 is also fine.
        (void)s::pop_event(out);

        s::SafetyState st{};
        s::get_state(st);
        (void)st;

        const s::SafetyAction a = s::inner_action();
        // Mode should never escalate to cutoff in this loop (no fatal events).
        INF_TEST_REQUIRE(a != s::SafetyAction::cutoff);
    }

    INF_TEST_MAIN_RETURN();
}
