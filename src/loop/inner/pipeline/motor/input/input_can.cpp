/**
 * @file input_can.cpp
 * @brief CAN input backend TU (Core, unified motor input contract).
 *
 * Provides the unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform CAN HAL declared in input_can.hpp. Stateless
 * apart from the platform layer's own CAN driver / mailbox state.
 *
 * Concurrency: single producer (inner loop). The unified accessors are
 * read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * [placeholder-version: input_can.cpp v7]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_can.hpp>

namespace can_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

namespace {

::inf_esc_core::init_registry::InitStatus
can_backend_init() noexcept {
    can_detail::inf_esc_core_hal_can_api_rev_1();
    can_detail::inf_esc_core_hal_can_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}

}  // namespace

// v2.1.0 Phase 2 migration.
INF_ESC_REGISTER_INIT_V2(
    motor_input_can,
    &can_backend_init,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);

extern "C" {

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return can_detail::inf_esc_core_hal_can_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return can_detail::inf_esc_core_hal_can_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // CAN frames may carry an ERPM field, but Core treats throttle as the
    // only normative input. Downstream code reads ERPM from the sensor
    // pipeline. api_input.hpp documents 0 as the "unavailable" sentinel.
    return 0u;
}

} // extern "C"
