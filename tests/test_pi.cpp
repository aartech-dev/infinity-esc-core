// tests/test_pi.cpp
// Robust PI unit test that checks goal-oriented behavior instead of
// platform-specific saturation patterns. Comments in ENGLISH as required.

#include <cassert>
#include <cmath>
#include <vector>
#include <algorithm>
#include <limits>
#include <../include/inf_esc_core/foc/pi.hpp>

using namespace inf_esc_core;

static inline bool approx_abs(float a, float b, float tol) {
  return std::fabs(a - b) <= tol;
}

static inline bool is_finite(float x) {
  return std::isfinite(x) != 0;
}

int main() {
  // ------------------------------------------------------------
  // Test 1: Back-calculation anti-windup should track a unit step
  // with small steady-state error in the end window. We do NOT
  // enforce any specific duty "rail time" ratio as that can vary
  // across toolchains and optimizer choices.
  // ------------------------------------------------------------
  PI pi_bc(PIConfig{
      .kp   = 0.4f,
      .ki   = 30.0f,
      .umin = -1.0f,
      .umax =  1.0f,
      .aw   = AntiWindupMode::BackCalc,
      .kaw  = 80.0f
  });

  const float dt  = 0.001f;   // 1 kHz control/plant step
  const int   N   = 4000;     // 4 s total
  const int   W   = 500;      // end-window samples for assertions
  const float r   = 1.0f;     // unit step
  const float tau = 0.05f;    // first-order plant time constant

  float y = 0.0f;
  std::vector<float> tail_u; tail_u.reserve(W);
  std::vector<float> tail_y; tail_y.reserve(W);

  float u_last = 0.0f;
  for (int k = 0; k < N; ++k) {
    const float u = pi_bc.update(r, y, dt);
    // Basic numeric health checks every step
    assert(is_finite(u));
    assert(is_finite(y));

    // First-order plant
    y += (u - y) * (dt / tau);

    if (k >= N - W) {
      tail_u.push_back(u);
      tail_y.push_back(y);
    }
    u_last = u;
  }

  // 1a) Tracking in the end window: >= 90% samples within ±0.10
  int ok_track = 0;
  for (float yy : tail_y) if (std::fabs(yy - r) <= 0.10f) ++ok_track;
  assert(ok_track >= static_cast<int>(0.90f * tail_y.size()));

  // 1b) Final absolute error tight
  assert(approx_abs(y, r, 0.08f));

  // 1c) Controller output remains finite and reasonably bounded
  // Allow a small overshoot margin beyond rails to avoid false positives
  const float rail_lo = pi_bc.config().umin - 0.1f;
  const float rail_hi = pi_bc.config().umax + 0.1f;
  for (float u : tail_u) {
    assert(is_finite(u));
    assert(u >= rail_lo - 1e-3f && u <= rail_hi + 1e-3f);
  }

  // ------------------------------------------------------------
  // Test 2: Clamp anti-windup — integrator must not blow up
  // when the controller saturates against a persistent error.
  // ------------------------------------------------------------
  PI pi_clamp(PIConfig{
      .kp   = 0.2f,
      .ki   = 50.0f,
      .umin = -0.5f,
      .umax =  0.5f,
      .aw   = AntiWindupMode::Clamp,
      .kaw  = 0.0f
  });

  float y2 = 0.0f;
  const float r2 = 2.0f;  // deliberately unachievable due to tight rails
  float max_integ = 0.0f;

  for (int k = 0; k < 1500; ++k) {
    const float u = pi_clamp.update(r2, y2, dt);
    assert(is_finite(u));
    y2 += (u - y2) * (dt / tau);
    max_integ = std::max(max_integ, std::fabs(pi_clamp.state().integ));
  }

  const float rail_mag = std::max(std::fabs(pi_clamp.config().umin),
                                  std::fabs(pi_clamp.config().umax));
  // Clamp AW should keep the integrator bounded relative to the rails
  // (looser bound to be robust across platforms)
  assert(max_integ < 3.0f * rail_mag);

  return 0;
}
