#pragma once
/**
 * @file config.hpp
 * @brief Global configuration structures for motor and controller parameters.
 */

#include <cstdint>

namespace infinity_esc_core {

  /** Basic motor parameters (electrical domain). */
  struct MotorConfig {
    uint8_t pole_pairs{7};         ///< Number of magnetic pole pairs
    float   resistance{0.05f};     ///< Phase resistance [ohm]
    float   inductance{0.00003f};  ///< Phase inductance [H]
    float   torque_constant{0.1f}; ///< Torque constant [Nm/A]
  };

  /** Controller configuration (control-loop tuning). */
  struct ControlConfig {
    float kp_d{0.2f};      ///< D-axis current loop proportional gain
    float ki_d{0.001f};    ///< D-axis current loop integral gain
    float kp_q{0.2f};      ///< Q-axis current loop proportional gain
    float ki_q{0.001f};    ///< Q-axis current loop integral gain
    float dt{0.0001f};     ///< Control-loop time step [s]
  };

  /** Safety and protection limits. */
  struct SafetyConfig {
    float over_current{50.0f};     ///< Overcurrent fault threshold [A]
    float over_voltage{25.0f};     ///< Overvoltage fault threshold [V]
    float under_voltage{18.0f};    ///< Undervoltage warning threshold [V]
    float under_voltage_recover{20.0f}; ///< Voltage recovery threshold [V]
    float over_temp{100.0f};       ///< Overtemperature fault threshold [°C]
    float warn_temp{85.0f};        ///< Temperature warning threshold [°C]
  };

  /** Aggregated configuration (for initialization or parameter load). */
  struct ESCConfig {
    MotorConfig    motor;
    ControlConfig  control;
    SafetyConfig   safety;
  };

  /** Return reference to default configuration instance. */
  const ESCConfig& DefaultConfig();

}  // namespace infinity::esc
