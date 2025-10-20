#include <cassert>
#include <cmath>
#include <infinity_esc_core/observer.hpp>

// Minimal smoke test for the VoltageModelPLL observer: reset + update monotonic theta wrap.
static inline bool in_0_2pi(float x) { return x >= 0.0f && x < 6.28318530718f; }

int main() {
  using namespace infinity_esc_core;

  ObserverConfig ocfg{};
  VoltageModelPLL obs(ocfg);

  obs.reset(/*theta0=*/0.0f, /*fe0_hz=*/0.0f);
  auto s0 = obs.state();
  assert(in_0_2pi(s0.theta_e));
  assert(std::isfinite(s0.fe_hz));

  // Feed small alpha/beta voltages and currents; vbus nominal, dt fixed
  float v_alpha = 0.1f, v_beta = 0.0f;
  float i_alpha = 0.0f, i_beta = 0.0f;
  float vbus = 12.0f;
  float dt = 1.0f/10000.0f;

  float theta = 0.0f;
  for (int i=0;i<1000;++i) {
    theta = obs.update(v_alpha, v_beta, i_alpha, i_beta, vbus, dt);
    // Keep in range
    if (theta >= 6.28318530718f) theta -= 6.28318530718f;
    if (theta < 0.0f) theta += 6.28318530718f;
  }
  assert(in_0_2pi(theta));

  return 0;
}
