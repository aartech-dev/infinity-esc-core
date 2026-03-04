#pragma once
/*
 * @file api_sensors.hpp
 * @brief Internal unified sensors API for the motor pipeline (Core).
 *
 * This header provides a stable internal contract for motor pipeline sensors.
 * The actual backend is selected at build time by CMake by linking exactly one
 * backend translation unit that provides the required unified C symbols.
 *
 * Core 6-step requires only the electrical sector in range [0..5].
 *
 * [placeholder-version: api_sensors.hpp v5]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

#ifndef INF_ESC_CORE_MOTOR_SENSORS_API_REV
#define INF_ESC_CORE_MOTOR_SENSORS_API_REV 2
#endif

namespace inf_esc_core::loop::inner::pipeline::motor::api::sensors {

  using base::u8;
  using base::u16;

  namespace detail {

    extern "C" {

    // Link-time API revision gate for baseline header contract.
    // Backend TU must always define rev_1.
    void inf_esc_core_motor_sensors_api_rev_1() noexcept;

    // Backend lifecycle.
    void inf_esc_core_motor_sensors_init() noexcept;

    // Optional: configure backend based on the active pipeline config snapshot.
    void inf_esc_core_motor_sensors_configure(
        const inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot* cfg) noexcept;

    // Electrical sector in range [0..5]. Producer must normalize.
    u8 inf_esc_core_motor_sensors_sector_0_5() noexcept;

    // Backend flags (bitmask), kept as u16 for packed snapshot efficiency.
    u16 inf_esc_core_motor_sensors_flags() noexcept;

#if (INF_ESC_CORE_MOTOR_SENSORS_API_REV >= 2)
    // Link-time API revision gate for extended angle contract.
    // Backend TU must define this symbol when rev2 is selected.
    void inf_esc_core_motor_sensors_api_rev_2() noexcept;

    // Electrical angle in Q16 unsigned turn representation [0..65535].
    // Value is meaningful only when angle_valid() is non-zero.
    u16 inf_esc_core_motor_sensors_angle_q16() noexcept;

    // 1 when angle_q16 is available and valid for this tick, 0 otherwise.
    u8 inf_esc_core_motor_sensors_angle_valid() noexcept;
#endif

    } // extern "C"

  } // namespace detail

  inline void init() noexcept {
    // Strong reference to the revision symbol without branches in the hot path.
    void (*volatile rev_1)() noexcept = &detail::inf_esc_core_motor_sensors_api_rev_1;
    (void)rev_1;
#if (INF_ESC_CORE_MOTOR_SENSORS_API_REV >= 2)
    void (*volatile rev_2)() noexcept = &detail::inf_esc_core_motor_sensors_api_rev_2;
    (void)rev_2;
#endif

    detail::inf_esc_core_motor_sensors_init();
  }

  inline void configure(const inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot* cfg) noexcept {
    detail::inf_esc_core_motor_sensors_configure(cfg);
  }

  inline u8 sector_0_5() noexcept {
    return detail::inf_esc_core_motor_sensors_sector_0_5();
  }

  inline u16 flags() noexcept {
    return detail::inf_esc_core_motor_sensors_flags();
  }

  inline u16 angle_q16() noexcept {
#if (INF_ESC_CORE_MOTOR_SENSORS_API_REV >= 2)
    return detail::inf_esc_core_motor_sensors_angle_q16();
#else
    return 0;
#endif
  }

  inline u8 angle_valid() noexcept {
#if (INF_ESC_CORE_MOTOR_SENSORS_API_REV >= 2)
    return detail::inf_esc_core_motor_sensors_angle_valid();
#else
    return 0;
#endif
  }

  inline void make_snapshot(inf_esc_core::loop::inner::pipeline::motor::api::SensorsSnapshot& out) noexcept {
    out.sector_0_5 = sector_0_5();
    out.flags = static_cast<inf_esc_core::base::u8>(flags() & 0xFFu);
    out.angle_q16 = angle_q16();
    out.angle_valid = angle_valid();
    out._reserved0 = 0;
  }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::sensors
