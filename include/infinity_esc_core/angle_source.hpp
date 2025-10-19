#pragma once
/**
 * @file angle_source.hpp
 * @brief Open-loop electrical angle with optional align hold + frequency ramp.
 *
 * API (matches examples/stm32_firmware/main.cpp expectations):
 *  - OpenLoopAngle()
 *  - OpenLoopAngle(const Config&)              // brace-init friendly (non-explicit)
 *  - OpenLoopAngle(float align_time_s,
 *                  float align_theta,
 *                  float ramp_time_s,
 *                  float f_target_hz)          // convenience
 *  - configure(const Config&)
 *  - reset(theta0_rad = 0, fe0_hz = 0)
 *  - update()                  // uses hal::get_time_us() delta
 *  - update(float dt_s)        // explicit dt
 *  - electrical_angle()        // radians [0, 2π)
 *  - electrical_speed_hz()     // Hz
 */

#include <cstdint>

namespace infinity_esc_core {

class OpenLoopAngle {
public:
  struct Config {
    // Phase 1: align
    float align_time_s{0.0f};  // how long to hold a fixed electrical angle
    float align_theta{0.0f};   // electrical angle [rad] during align

    // Phase 2: ramp to target frequency
    float ramp_time_s{0.0f};   // time to reach target frequency
    float f_target_hz{0.0f};   // target electrical frequency
  };

  OpenLoopAngle();
  // NOTE: non-explicit on purpose so that brace-init works in older toolchains
  OpenLoopAngle(const Config& cfg);
  OpenLoopAngle(float align_time_s, float align_theta, float ramp_time_s, float f_target_hz);

  void configure(const Config& cfg);

  /** Reset angle/speed state. */
  void reset(float theta0_rad = 0.0f, float fe0_hz = 0.0f);

  /** Update with implicit dt from hal::get_time_us(). */
  [[nodiscard]] float update();

  /** Update with explicit dt (seconds). */
  [[nodiscard]] float update(float dt_s);

  /** Current electrical angle in radians [0, 2π). */
  [[nodiscard]] float electrical_angle() const { return theta_e_; }

  /** Current electrical speed (Hz). */
  [[nodiscard]] float electrical_speed_hz() const { return fe_hz_; }

private:
  Config cfg_{};

  float  theta_e_{0.0f};     // electrical angle [rad], wrapped to [0, 2π)
  float  fe_hz_{0.0f};       // electrical speed [Hz]

  // Align phase bookkeeping
  float  align_left_s_{0.0f};

  // For no-arg update() timing
  std::uint32_t last_us_{0};
};

} // namespace infinity_esc_core
