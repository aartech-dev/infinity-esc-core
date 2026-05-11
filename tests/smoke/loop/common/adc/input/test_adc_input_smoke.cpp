/**
 * @file test_adc_input_smoke.cpp
 * @brief Smoke test for inf_esc_core::loop::common::adc::input.
 *
 * Verifies the public entry points link, init/make_snapshot can be invoked
 * many times in a row without crash, and the snapshot remains within its
 * documented size. No assertions about field values beyond layout integrity;
 * field-level behaviour belongs to the unit tests.
 *
 * [placeholder-version: test_adc_input_smoke.cpp v1]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <support/inf_test_runner.hpp>

namespace adc = inf_esc_core::loop::common::adc::input::api;

int main() {
    INF_TEST_CASE("adc_input_smoke");

    adc::init();

    for (int i = 0; i < 1024; ++i) {
        adc::AdcInputSnapshot s{};
        adc::make_snapshot(s);
        // Touch every byte to ensure no MSAN/UB around the buffer; sizeof
        // is locked to 8 by the header static_assert.
        unsigned char* raw = reinterpret_cast<unsigned char*>(&s);
        unsigned acc = 0;
        for (unsigned k = 0; k < sizeof(s); ++k) {
            acc += raw[k];
        }
        // host_stub must zero-fill; any non-zero on this backend is a bug.
        INF_TEST_REQUIRE_EQ(acc, 0u);
    }

    INF_TEST_MAIN_RETURN();
}
