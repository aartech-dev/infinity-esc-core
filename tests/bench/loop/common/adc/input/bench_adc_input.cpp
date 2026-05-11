/**
 * @file bench_adc_input.cpp
 * @brief Microbenchmarks for inf_esc_core::loop::common::adc::input.
 *
 * Measures per-iteration latency for the inner-loop hot paths so trend curves
 * can be tracked across releases. Backend assumed by these benches: host_stub
 * (zero-fill semantics) — the platform backend would require a mock HAL TU
 * and is not exercised here.
 *
 * Output lines (CSV-parseable by CI):
 *   BENCH name=<id> iters=<n> total_us=<x> per_iter_ns=<y>
 *
 * The ceilings are intentionally loose to absorb host-side scheduling jitter;
 * the primary signal is the BENCH line that downstream tooling parses into a
 * trend graph.
 *
 * [placeholder-version: bench_adc_input.cpp v1]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <support/inf_test_runner.hpp>

namespace adc = inf_esc_core::loop::common::adc::input::api;

int main() {
    INF_TEST_CASE("bench_adc_input");

    adc::init();

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    // 1) make_snapshot via the inline C++ wrapper (reference-typed argument).
    //    This is the path the inner loop actually uses.
    {
        // `volatile`-flagged sink so the compiler cannot delete the snapshot
        // calls as dead code; the address is taken in every iteration.
        adc::AdcInputSnapshot s{};
        volatile adc::AdcInputSnapshot* sink = &s;
        INF_BENCH_RUN("adc_input_make_snapshot", kIter, per_iter_ns,
            [sink](unsigned long /*i*/) {
                adc::make_snapshot(*const_cast<adc::AdcInputSnapshot*>(sink));
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1500); // generous host ceiling
    }

    // 2) init() pelkkä polku — invoked rarely but should remain trivial.
    INF_BENCH_RUN("adc_input_init", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            adc::init();
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1000);

    // 3) Combined init + make_snapshot — surfaces any cross-call overhead.
    {
        adc::AdcInputSnapshot s{};
        volatile adc::AdcInputSnapshot* sink = &s;
        INF_BENCH_RUN("adc_input_init_plus_make_snapshot", kIter, per_iter_ns,
            [sink](unsigned long /*i*/) {
                adc::init();
                adc::make_snapshot(*const_cast<adc::AdcInputSnapshot*>(sink));
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 2500);
    }

    // 4) Raw extern "C" entry — quantifies the inline-wrapper overhead vs the
    //    direct ABI symbol. Both should be near-identical; a regression here
    //    would mean the wrapper grew non-trivial work.
    {
        adc::AdcInputSnapshot s{};
        volatile adc::AdcInputSnapshot* sink = &s;
        INF_BENCH_RUN("adc_input_raw_extern_c", kIter, per_iter_ns,
            [sink](unsigned long /*i*/) {
                adc::detail::inf_esc_core_adc_input_make_snapshot(
                    const_cast<adc::AdcInputSnapshot*>(sink));
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1500);
    }

    // 5) 1 M iteration burst — long enough to amortize startup cost and
    //    surface any micro-architectural anomalies. No ceiling: this entry
    //    exists purely for trend-graph stability.
    {
        adc::AdcInputSnapshot s{};
        volatile adc::AdcInputSnapshot* sink = &s;
        constexpr unsigned long kBurstIter = 1000000ul;
        INF_BENCH_RUN("adc_input_make_snapshot_burst_1m", kBurstIter, per_iter_ns,
            [sink](unsigned long /*i*/) {
                adc::make_snapshot(*const_cast<adc::AdcInputSnapshot*>(sink));
            });
        // No ceiling assertion — pure trend signal.
    }

    INF_TEST_MAIN_RETURN();
}
