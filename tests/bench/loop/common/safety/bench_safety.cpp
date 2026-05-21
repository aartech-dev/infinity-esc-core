/**
 * @file bench_safety.cpp
 * @brief Microbenchmarks for the safety subsystem (Core).
 *
 * Measures per-iteration latency for the inner-loop hot paths so trend
 * curves can be tracked across releases. Ceiling enforcement is intentionally
 * loose to avoid CI flake; the primary signal is the BENCH-line output that
 * a CI step parses into a CSV.
 *
 * Output lines:
 *   BENCH name=<id> iters=<n> total_us=<x> per_iter_ns=<y>
 *
 * [placeholder-version: bench_safety.cpp v1]
 */

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_hal_faults.hpp>

namespace s = inf_esc_core::loop::common::safety::api;
namespace sd = inf_esc_core::loop::common::safety;

namespace {

    // Drain helper to keep the ring from staying full during bench runs.
    void drain() noexcept {
        s::SafetyEvent e{};
        while (s::pop_event(e) == 1u) {
        }
    }

} // namespace

int main() {
    INF_TEST_CASE("bench_safety");

    s::init();
    sd::detector_reset();
    inf_test::mock_hal::reset_all();

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    // 1) publish_event hot path (info severity, no escalation).
    INF_BENCH_RUN("safety_publish_info", kIter, per_iter_ns,
        [](unsigned long i) {
            s::publish_event(static_cast<s::u16>(i & 0xFFFFu),
                             s::Severity::info,
                             s::EventSource::system,
                             static_cast<s::u32>(i),
                             0u);
            // Drain in batches so the ring does not stay full.
            if ((i & 0x1Fu) == 0u) {
                drain();
            }
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 5000); // 5 us ceiling on host.

    // 2) get_state SeqLock reader.
    INF_BENCH_RUN("safety_get_state", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            s::SafetyState st{};
            s::get_state(st);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1000); // 1 us ceiling.

    // 3) inner_action mode->action mapping.
    s::init();
    INF_BENCH_RUN("safety_inner_action", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            (void)s::inner_action();
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1000);

    // 4) detector_vbus_update steady-state (no event publish path).
    s::init();
    sd::detector_reset();
    INF_BENCH_RUN("safety_detector_vbus_normal", kIter, per_iter_ns,
        [](unsigned long i) {
            sd::detector_vbus_update(2000u, 0u, static_cast<s::u32>(i));
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 2000);

    // 5) detector_hardware_trips with no faults active.
    inf_test::mock_hal::reset_all();
    INF_BENCH_RUN("safety_detector_hw_trips_clear", kIter, per_iter_ns,
        [](unsigned long i) {
            sd::detector_hardware_trips(static_cast<s::u32>(i));
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 2000);

    INF_TEST_MAIN_RETURN();
}
