/**
 * @file input_dshot_rate600.cpp
 * @brief DShot600 motor input backend TU (Core, unified motor input contract).
 *
 * Provides the unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform DShot600 HAL declared in
 * input_dshot_rate600.hpp. Rate is fixed to DShot600 by selecting this TU
 * at build time; the platform TU in the board/MCU repo implements the
 * actual decoder.
 *
 * Concurrency: single producer (inner loop). The unified accessors are
 * read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * [placeholder-version: input_dshot_rate600.cpp v9]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_dshot_rate600.hpp>

namespace dshot_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

namespace {

::inf_esc_core::init_registry::InitStatus
dshot600_backend_init() noexcept {
    dshot_detail::inf_esc_core_hal_dshot600_api_rev_1();
    dshot_detail::inf_esc_core_hal_dshot600_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}

}  // namespace

// v2.1.0 Phase 2 migration.
INF_ESC_REGISTER_INIT_V2(
    motor_input_dshot600,
    &dshot600_backend_init,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);

extern "C" {

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot600_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot600_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // Forward DShot input does not produce an electrical RPM estimate.
    // Downstream code reads ERPM from the sensor pipeline.
    return 0u;
}

} // extern "C"
