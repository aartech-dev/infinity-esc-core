/**
 * @file bench_inner_pipeline_endurance.cpp
 * @brief Endurance benchmark for the inner orchestrator + motor pipeline.
 *
 * 1 000 000 ticks at the host equivalent of 96 kHz (~10.4 s simulated).
 * The intent is twofold:
 *   1. Capture an aggregate per-iter cost for the entire inner loop.
 *   2. Detect drift / leak: compare the per-iter timing of the first
 *      100 000 ticks against the last 100 000 ticks. A growing average
 *      points at hidden state accumulation (which is fatal at 96 kHz
 *      over a real race lap of 100k+ ticks).
 *
 * Drive command is shaped as a slow sine wave across the run so the
 * orchestrator exercises drive / floating transitions naturally.
 *
 * BENCH lines:
 *   BENCH name=inner_pipeline_endurance      iters=1000000 ...
 *   BENCH name=inner_pipeline_first_100k     iters=100000  ...
 *   BENCH name=inner_pipeline_last_100k      iters=100000  ...
 *
 * Final cycle budgets come from ARM Docker bench runs; this host bench
 * is a directional signal.
 *
 * [placeholder-version: bench_inner_pipeline_endurance.cpp v1]
 */

#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_apply_actuation.hpp>
#include <support/mock_motor_control_update.hpp>
#include <support/mock_hal_observer.hpp>
#include <support/mock_hal_pwm.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

namespace {
inf_esc_core::base::u16 g_mock_vbus_raw = 2000u;
}

extern "C" {
void inf_esc_core_adc_input_api_rev_1() noexcept {}
void inf_esc_core_adc_input_init() noexcept {}
void inf_esc_core_adc_input_make_snapshot(
        inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept {
    if (!out) return;
    *out = inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot{};
    out->vbus_raw = g_mock_vbus_raw;
}
} // extern "C"

namespace {

// Coarse triangular drive profile across the run — avoids libm entirely
// and gives a deterministic ramp-up / ramp-down that the orchestrator
// has to keep up with.
inf_esc_core::base::u16 drive_for_iter(unsigned long i, unsigned long total) noexcept {
    const unsigned long half = total / 2u;
    const unsigned long phase = (i < half) ? i : (total - i);
    const unsigned long scale = (half == 0u) ? 1u : half;
    return static_cast<inf_esc_core::base::u16>((30000u * phase) / scale);
}

void prep() {
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    g_mock_vbus_raw = 2000u;
    inf_esc_core_motor_pipeline_init();
    safety_api::init();
    inner_api::inf_esc_core_inner_orchestrator_init();
    inf_test::mock_motor_control_update::set_override(true);
    inf_test::mock_motor_control_update::set_brake_strength_q15(0u);
}

} // namespace

int main() {
    INF_TEST_CASE("bench_inner_pipeline_endurance");
    prep();

    constexpr unsigned long kTotalIter = 1000000ul;
    constexpr unsigned long kWindow    = 100000ul;
    double per_iter_ns_total = 0.0;
    double per_iter_ns_first = 0.0;
    double per_iter_ns_last = 0.0;

    // Whole run.
    INF_BENCH_RUN("inner_pipeline_endurance", kTotalIter, per_iter_ns_total,
        [&](unsigned long i) {
            inf_test::mock_motor_control_update::set_drive_q15(
                drive_for_iter(i, kTotalIter));
            inner_api::inf_esc_core_inner_orchestrator_tick();
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns_total, 20000); // 20 us host ceiling

    // First 100k window in isolation (re-prep so the run is comparable).
    prep();
    INF_BENCH_RUN("inner_pipeline_first_100k", kWindow, per_iter_ns_first,
        [&](unsigned long i) {
            inf_test::mock_motor_control_update::set_drive_q15(
                drive_for_iter(i, kWindow));
            inner_api::inf_esc_core_inner_orchestrator_tick();
        });

    // Run a long warm-up of (kTotalIter - kWindow) ticks, then sample
    // the last 100k window in isolation.
    prep();
    for (unsigned long i = 0; i < (kTotalIter - kWindow); ++i) {
        inf_test::mock_motor_control_update::set_drive_q15(
            drive_for_iter(i, kTotalIter));
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }
    INF_BENCH_RUN("inner_pipeline_last_100k", kWindow, per_iter_ns_last,
        [&](unsigned long i) {
            inf_test::mock_motor_control_update::set_drive_q15(
                drive_for_iter((kTotalIter - kWindow) + i, kTotalIter));
            inner_api::inf_esc_core_inner_orchestrator_tick();
        });

    // Drift check — last 100k must not be more than 25 % slower than the
    // first 100k. Tighter bounds belong to the ARM bench.
    if (per_iter_ns_first > 0.0) {
        const double drift_ratio = per_iter_ns_last / per_iter_ns_first;
        INF_TEST_REQUIRE(drift_ratio < 1.25);
    }

    INF_TEST_MAIN_RETURN();
}
