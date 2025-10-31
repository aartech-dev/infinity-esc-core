#pragma once
/**
 * @file estimator.hpp
 * @brief Rotor position and speed estimation (simplified observer model).
 *
 * This component estimates the electrical angle (theta) and angular velocity (omega)
 * from current and voltage vectors. In early versions, this is a low-pass filter-based
 * numerical integrator, suitable for simulation and initial control tests.
 */

#include "infinity_esc_core/math.hpp"

namespace infinity_esc_core {

  /**
   * @class Estimator
   * @brief Estimates rotor electrical position and speed.
   */
  class Estimator {
  public:
    Estimator() = default;

    /** Reset internal state */
    void reset();

    /** Update estimation using most recent voltage and current samples. */
    void update(const Vec2& v_dq, const Vec2& i_dq, float dt);

    /** Return last estimated electrical angle (radians). */
    [[nodiscard]] float theta() const { return _theta; }

    /** Return last estimated electrical speed (rad/s). */
    [[nodiscard]] float omega() const { return _omega; }

  private:
    float _theta{0.0f};   ///< estimated electrical angle
    float _omega{0.0f};   ///< estimated electrical angular speed
    LowPass1 _omega_filter{0.0f, 0.05f}; ///< low-pass filter for speed
  };

} // namespace infinity::esc
