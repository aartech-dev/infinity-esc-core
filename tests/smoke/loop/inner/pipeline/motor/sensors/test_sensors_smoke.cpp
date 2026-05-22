/**
 * @file test_sensors_smoke.cpp
 * @brief Smoke test for the motor sensors backend (Core).
 *
 * Drives whichever backend is selected through 4096 ticks of mixed input.
 * Surfaces crashes or invariants broken at build-time changes.
 *
 * [placeholder-version: test_sensors_smoke.cpp v1]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <support/inf_test_runner.hpp>

#if defined(INF_ESC_TEST_SENSORS_BACKEND_OBSERVER)
#include <inf_esc_core/loop/inner/pipeline/motor/sensors/detail/api_platform_observer.hpp>
#include <support/mock_hal_observer.hpp>
#elif defined(INF_ESC_TEST_SENSORS_BACKEND_HALL)
#include <support/mock_hal_sensors.hpp>
#endif

namespace api_sensors = inf_esc_core::loop::inner::pipeline::motor::api::sensors;

int main() {
    INF_TEST_CASE("sensors_smoke");
    inf_esc_core::init_registry::inf_esc_core_run_init_registry();

    inf_esc_core::base::u32 seed = 0xDEADBEEFu;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };
    // The PRNG is only consumed under one of the
    // INF_ESC_TEST_SENSORS_BACKEND_{OBSERVER,HALL} branches inside the
    // loop. Mark seed + next as intentionally used in every build
    // configuration so -Werror=unused-but-set-variable does not fire
    // when neither branch is selected.
    (void)next;
    (void)seed;

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
#if defined(INF_ESC_TEST_SENSORS_BACKEND_OBSERVER)
        inf_esc_core::loop::inner::pipeline::motor::sensors::detail::ObserverSample s{};
        s.v_alpha = static_cast<float>((next() & 0xFF) - 128) * 0.05f;
        s.v_beta  = static_cast<float>((next() & 0xFF) - 128) * 0.05f;
        s.vbus = 12.0f;
        s.dt_s = 1.0e-4f;
        inf_test::mock_hal_observer::set_sample(s);
#elif defined(INF_ESC_TEST_SENSORS_BACKEND_HALL)
        inf_test::mock_hal_sensors::set_sector(static_cast<inf_esc_core::base::u8>(next() % 6u));
#endif
        const auto sec = api_sensors::sector_0_5();
        INF_TEST_REQUIRE(sec < 6u);
    }

    INF_TEST_MAIN_RETURN();
}
