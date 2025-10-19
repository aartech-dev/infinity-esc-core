#pragma once
/**
 * @file angle_source.hpp
 * @brief Angle sources for FOC (open-loop placeholder implementation).
 */

#include <cstdint>

namespace infinity_esc_core {

  /**
   * Open-loop electrical angle generator.
   * Converts a dimensionless command (e.g. -1..+1) to electrical angular speed
   * and integrates it to produce an electrical angle.
   */
  class OpenLoopAngle {
  public:
    struct Config {
      // Electrical rad/s when command == +1.0f
      float max_elec_rad_per_s = 2.0f * 3.14159265358979323846f * 400.0f; // 400 eHz
      // Control step time [s]
      float dt_s = 0.0001f; // 10 kHz
    };

    /** Default ctor uses default Config. */
    OpenLoopAngle();

    /** Explicit configuration ctor. */
    explicit OpenLoopAngle(const Config& cfg);

    /** Set new configuration at runtime. */
    void configure(const Config& cfg);

    /** Set input command (typically -1..+1). */
    void set_command(float cmd);

    /** Reset angle to theta_elec [rad]. */
    void reset(float theta_elec_rad = 0.0f);

    /** One control step; returns new electrical angle in [rad]. */
    float update();

    /** Getters. */
    [[nodiscard]] float angle() const { return theta_elec_rad_; }
    [[nodiscard]] float omega() const { return omega_elec_rad_s_; }
    [[nodiscard]] Config config() const { return cfg_; }

  private:
    Config cfg_{};
    float cmd_ = 0.0f;
    float omega_elec_rad_s_ = 0.0f;
    float theta_elec_rad_   = 0.0f;
  };

} // namespace infinity_esc_core
