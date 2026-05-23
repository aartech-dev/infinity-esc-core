/**
 * @file input_analog_throttle.cpp
 * @brief Analog-throttle input backend TU (Core, unified motor input contract).
 *
 * Per ADR 0008. Parallel sibling to input_pwm.cpp. Provides the
 * unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform analog-throttle HAL declared in
 * input_analog_throttle.hpp. Stateless apart from the platform
 * layer's ADC sequencer / scale state.
 *
 * Concurrency: single producer (inner loop). The unified accessors
 * are read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * Override: an external repo can replace this TU through the CMake
 * hook inf_esc_extend_motor_input_selection if it needs a different
 * platform surface (e.g. tier-conditioned bridge with median +
 * EMA filters — see esc.engine's input_analog_throttle_engine.cpp).
 * Core ABI (rev_2) stays stable for those overrides.
 *
 * [placeholder-version: input_analog_throttle.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_analog_throttle.hpp>

namespace at_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

namespace {

// Backend init. The init registry iterator calls this once at boot
// (via inner_orchestrator_init → run_init_registry). The link-pinned
// HAL rev_1 invocation forces the platform analog-throttle HAL to be
// required at link time; a missing or mismatched HAL fails the link
// instead of producing UB at runtime.
::inf_esc_core::init_registry::InitStatus
analog_throttle_backend_init() noexcept {
    at_detail::inf_esc_core_hal_analog_throttle_api_rev_1();
    at_detail::inf_esc_core_hal_analog_throttle_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}

}  // namespace

// v2.1.0 Phase 2 migration.
INF_ESC_REGISTER_INIT_V2(
    motor_input_analog_throttle,
    &analog_throttle_backend_init,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);

extern "C" {

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return at_detail::inf_esc_core_hal_analog_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return at_detail::inf_esc_core_hal_analog_throttle_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // Analog throttle does not produce an electrical RPM estimate.
    // Downstream code reads ERPM from the sensor pipeline. The
    // api_input.hpp contract documents 0 as the "unavailable" sentinel.
    return 0u;
}

} // extern "C"
