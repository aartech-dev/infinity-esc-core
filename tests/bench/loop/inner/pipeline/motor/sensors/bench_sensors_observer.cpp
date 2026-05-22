/**
 * @file bench_sensors_observer.cpp
 * @brief Microbenchmarks for the Core sensorless observer backend.
 *
 * Bench is meaningful only with the observer backend; under stub/hall
 * builds this self-passes. The host x86 figures here are a directional
 * signal; final cycle budgets come from ARM Docker bench runs.
 *
 * [placeholder-version: bench_sensors_observer.cpp v1]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <support/inf_test_runner.hpp>

#if defined(INF_ESC_TEST_SENSORS_BACKEND_OBSERVER)
#include <inf_esc_core/loop/inner/pipeline/motor/sensors/detail/api_platform_observer.hpp>
#include <support/mock_hal_observer.hpp>

namespace api_sensors = inf_esc_core::loop::inner::pipeline::motor::api::sensors;
namespace obs_detail = inf_esc_core::loop::inner::pipeline::motor::sensors::detail;

int main() {
    INF_TEST_CASE("bench_sensors_observer");
    inf_esc_core::init_registry::inf_esc_core_run_init_registry();

    obs_detail::ObserverSample s{};
    s.v_alpha = 3.0f;
    s.v_beta = 1.5f;
    s.vbus = 12.0f;
    s.dt_s = 1.0e-4f;
    inf_test::mock_hal_observer::set_sample(s);

    constexpr unsigned long kIter = 100000ul;
    double per_iter_ns = 0.0;

    INF_BENCH_RUN("sensors_observer_sector_call", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            (void)api_sensors::sector_0_5();
        });
    // Ceiling intentionally loose; final budget validated on ARM target.
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 5000);

    INF_BENCH_RUN("sensors_observer_make_snapshot", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            inf_esc_core::loop::inner::pipeline::motor::api::SensorsSnapshot snap{};
            api_sensors::make_snapshot(snap);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 5000);

    INF_TEST_MAIN_RETURN();
}

#else

int main() { return 0; }

#endif
