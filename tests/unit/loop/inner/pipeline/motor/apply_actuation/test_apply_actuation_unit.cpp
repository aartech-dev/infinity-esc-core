/**
 * @file test_apply_actuation_unit.cpp
 * @brief Unit tests for the unified Core apply-actuation TU.
 *
 * Backend selection: when INFINITY_BUILD_MCU=ON the platform TU is built
 * (apply_actuation_platform.cpp) and forwards into the platform HAL; on
 * host builds the host_stub TU is built and is a documented no-op. Tests
 * here run on host and therefore primarily verify the host_stub
 * behaviour and the inline header wrapper.
 *
 * The platform-side rev_1 link-pin is verified by linking the test
 * binary against the platform HAL mock (which provides the rev_1 symbol);
 * if the symbol were missing the link would fail.
 *
 * [placeholder-version: test_apply_actuation_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_hal_apply_actuation.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {

void rev_1_link_pinned() {
    INF_TEST_CASE("rev_1_link_pinned");
    inner_api::detail::inf_esc_core_apply_actuation_api_rev_1();
    INF_TEST_REQUIRE(true);
}

void hal_rev_1_link_pinned() {
    INF_TEST_CASE("hal_rev_1_link_pinned");
    inner_api::inf_esc_core_hal_apply_actuation_api_rev_1();
    INF_TEST_REQUIRE(true);
}

void inline_wrapper_forwards_to_unified_entry() {
    INF_TEST_CASE("inline_wrapper_forwards_to_unified_entry");
    // The unified entry on host is a no-op (host_stub) — but the wrapper
    // must still compile and run without error. Construct a frame and
    // pass it through; the test passes if the call completes.
    inf_test::mock_hal_apply_actuation::reset();
    motor_api::ActuationFrame f{};
    f.mode = motor_api::ActuationMode::drive;
    f.duty_q15 = 12345u;
    inner_api::apply_actuation(&f);
    // host_stub does not touch the HAL, so the HAL mock counter stays at 0.
    INF_TEST_REQUIRE_EQ(inf_test::mock_hal_apply_actuation::call_count(), 0u);
}

void null_frame_is_safe() {
    INF_TEST_CASE("null_frame_is_safe");
    inf_test::mock_hal_apply_actuation::reset();
    inner_api::apply_actuation(nullptr);
    INF_TEST_REQUIRE_EQ(inf_test::mock_hal_apply_actuation::call_count(), 0u);
}

void direct_unified_call_is_safe() {
    INF_TEST_CASE("direct_unified_call_is_safe");
    inf_test::mock_hal_apply_actuation::reset();
    motor_api::ActuationFrame f{};
    inner_api::detail::inf_esc_core_apply_actuation(&f);
    inner_api::detail::inf_esc_core_apply_actuation(nullptr);
    // Still 0 on host_stub — both calls are no-ops.
    INF_TEST_REQUIRE_EQ(inf_test::mock_hal_apply_actuation::call_count(), 0u);
}

void hal_mock_records_only_what_it_is_asked() {
    INF_TEST_CASE("hal_mock_records_only_what_it_is_asked");
    // Sanity-check the mock itself: a direct HAL call records the frame.
    inf_test::mock_hal_apply_actuation::reset();
    motor_api::ActuationFrame f{};
    f.mode = motor_api::ActuationMode::brake;
    f.duty_q15 = 7777u;
    inner_api::inf_esc_core_hal_apply_actuation(&f);
    INF_TEST_REQUIRE_EQ(inf_test::mock_hal_apply_actuation::call_count(), 1u);
    const auto& last = inf_test::mock_hal_apply_actuation::last_frame();
    INF_TEST_REQUIRE(last.mode == motor_api::ActuationMode::brake);
    INF_TEST_REQUIRE_EQ(last.duty_q15, 7777u);
}

} // namespace

int main() {
    rev_1_link_pinned();
    hal_rev_1_link_pinned();
    inline_wrapper_forwards_to_unified_entry();
    null_frame_is_safe();
    direct_unified_call_is_safe();
    hal_mock_records_only_what_it_is_asked();
    INF_TEST_MAIN_RETURN();
}
