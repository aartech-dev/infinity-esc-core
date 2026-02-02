#include "../../include/inf_esc_core/foc/estimator.hpp"
#include <cmath>

namespace inf_esc_core {

  void Estimator::reset() {
    _theta = 0.0f;
    _omega = 0.0f;
    _omega_filter.y = 0.0f;
  }

  void Estimator::update(const Vec2& v_dq, const Vec2& i_dq, float dt) {
    // Very simple observer model:
    // d(theta)/dt = omega
    // Here we simulate omega as proportional to torque-producing current Iq.
    constexpr float TORQUE_CONST = 100.0f; // scaling factor for simulation
    float omega_raw = TORQUE_CONST * i_dq.y;

    // Filter angular velocity for stability
    _omega = _omega_filter.update(omega_raw);

    // Integrate an angle with wrap-around
    _theta += _omega * dt;
    _theta = wrap_angle(_theta);

    (void)v_dq; // reserved for future back-EMF computation
  }

} // namespace inf_esc
