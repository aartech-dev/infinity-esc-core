#pragma once
/**
 * @file foc_core.hpp
 * @brief Core Field-Oriented Control (FOC) algorithm skeleton.
 *
 * Provides the control loop interface and state representation
 * for BLDC motor current regulation in d-q coordinates.
 */

#include "infinity_esc_core/math.hpp"
#include "infinity_esc_core/drivers.hpp"

namespace infinity_esc_core {

  /**
   * @class FocCore
   * @brief Field-Oriented Control engine (skeleton implementation).
   */
  class FocCore {
  public:
    /** Initialize internal state and hardware interfaces. */
    static void init();

    /** Perform one control-loop update iteration. */
    static void update();

    /** Set desired torque-producing and flux currents (Id, Iq). */
    static void setTarget(const Vec2& dq_ref);

    /** Provide the most recent measured 3-phase currents. */
    static void setMeasuredCurrents(const Vec3& i_abc);

    /** Return the most recent voltage command (for diagnostics). */
    static Vec2 getVoltageCommand();

  private:
    static Vec3  _i_abc;     ///< last measured phase currents
    static Vec2  _dq_ref;    ///< desired d-q currents
    static Vec2  _v_dq_cmd;  ///< computed voltage vector

    // Simplified control parameters
    static float _kp;  ///< proportional gain
    static float _ki;  ///< integral gain
    static Vec2  _integrator;
  };

}  // namespace infinity::esc
