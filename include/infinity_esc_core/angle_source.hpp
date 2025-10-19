#pragma once
/**
 * @file angle_source.hpp
 * @brief Open-loop electrical angle generator with simple frequency ramp.
 *
 * API:
 *  - OpenLoopAngle()
 *  - OpenLoopAngle(const Config&)
 *  - OpenLoopAngle(float ramp_time_s, float f_target_hz)   // convenience
 *  - configure(const Config&)
 *  - reset(theta0_rad, fe0_hz)
 *  - update()                    // uses hal::get_time_us() delta
 *  - update(float dt_s)          // explicit dt
 *  - electrical_angle()          // radians [0, 2π)
 *  - electrical_speed_hz()       // Hz
 */

#include <cstdint>

namespace infinity_esc_core {

  class OpenLoopAngle {
  public:
    struct Config {
      float ramp_time_s{0.0f};  // time to reach target frequency (s)
      float f_target_hz{0.0f};  // target electrical frequency (Hz)
    };

    OpenLoopAngle();
    explicit OpenLoopAngle(const Config& cfg);
    OpenLoopAngle(float ramp_time_s, float f_target_hz); // convenience

    void configure(const Config& cfg);

    /** Reset angle/speed state. */
    void reset(float theta0_rad = 0.0f, float fe0_hz = 0.0f);

    /**
     * Update angle using an internal dt based on a monotonic timer.
     * Falls back to a small fixed step if timer is not available.
     * Returns current electrical angle in radians [0, 2π).
     */
    [[nodiscard]] float update();

    /**
     * Update angle by an explicit dt (seconds). If dt <= 0, state is not advanced.
     * Returns current electrical angle in radians [0, 2π).
     */
    [[nodiscard]] float update(float dt_s);

    /** Current electrical angle in radians [0, 2π). */
    [[nodiscard]] float electrical_angle() const { return theta_e_; }

    /** Current electrical speed (Hz). */
    [[nodiscard]] float electrical_speed_hz() const { return fe_hz_; }

  private:
    Config cfg_{};
    float  theta_e_{0.0f};     // electrical angle [rad], wrapped to [0, 2π)
    float  fe_hz_{0.0f};       // electrical speed [Hz]

    // For no-arg update() timing
    std::uint32_t last_us_{0};
  };

} // namespace infinity_esc_core
