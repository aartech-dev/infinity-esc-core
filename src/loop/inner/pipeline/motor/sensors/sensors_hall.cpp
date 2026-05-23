/**
 * @file sensors_hall.cpp
 * @brief Hall-based sensors backend TU (Core).
 *
 * Provides the unified motor sensors C symbols consumed by api_sensors.hpp.
 * The platform / board repo provides the actual hall sampling and sector
 * decode. Producer must already normalise sector into [0..5].
 *
 * Concurrency: single producer (inner loop). Hall path is stateless from
 * the Core side; the platform layer owns any debounce / direction state.
 *
 * [placeholder-version: sensors_hall.cpp v6]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>

// Generic Platform Hall/Sector ABI (Implemented by board/MCU repo).
extern "C" {
void inf_esc_core_hal_sensors_init() noexcept;
inf_esc_core::base::u8 inf_esc_core_hal_sensors_sector_0_5() noexcept;
inf_esc_core::base::u16 inf_esc_core_hal_sensors_flags() noexcept;
}

namespace {
::inf_esc_core::init_registry::InitStatus
sensors_hall_backend_init() noexcept {
    inf_esc_core_hal_sensors_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

// v2.1.0 Phase 2 migration.
INF_ESC_REGISTER_INIT_V2(
    motor_sensors_hall,
    &sensors_hall_backend_init,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);

extern "C" {

void inf_esc_core_motor_sensors_configure(
    const inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot* /*cfg*/) noexcept {
}

inf_esc_core::base::u8 inf_esc_core_motor_sensors_sector_0_5() noexcept {
    return inf_esc_core_hal_sensors_sector_0_5();
}

inf_esc_core::base::u16 inf_esc_core_motor_sensors_flags() noexcept {
    return inf_esc_core_hal_sensors_flags();
}

inf_esc_core::base::u16 inf_esc_core_motor_sensors_angle_q16() noexcept {
    // Hall backend does not provide a continuous electrical angle in Core M1.2.
    return 0;
}

inf_esc_core::base::u8 inf_esc_core_motor_sensors_angle_valid() noexcept {
    return 0;
}

} // extern "C"
