#include <cassert>
#include <cmath>
#include <algorithm>   // std::max
#include <../include/inf_esc_core/control/transform.hpp>
#include <../include/inf_esc_core/control/svpwm.hpp>

static inline bool approx(float a, float b, float eps=1e-4f) {
  return std::fabs(a-b) <= eps * (1.0f + std::max(std::fabs(a), std::fabs(b)));
}

int main() {
  using namespace inf_esc_core;

  // --- Clarke/Park invertibility round-trip ---
  const float ia = 1.23f, ib = -0.42f;
  float alpha=0, beta=0;
  Clarke::to_alpha_beta(ia, ib, alpha, beta);

  // Try a few angles
  for (float th = 0.0f; th < 6.2831853f; th += 0.5f) {
    float id=0, iq=0;
    Park::to_dq(alpha, beta, th, id, iq);

    float alpha2=0, beta2=0;
    Park::inv(id, iq, th, alpha2, beta2);

    assert(approx(alpha, alpha2, 1e-3f));
    assert(approx(beta,  beta2,  1e-3f));
  }

  // --- SVPWM linear region scaling ---
  {
    float v_alpha = 2.0f, v_beta = 1.0f;
    float vbus = 5.0f;
    float scale = 1.0f;
    svpwm_apply_saturated(v_alpha, v_beta, vbus, &scale);
    // In linear region scale <= 1 and >= 0
    assert(scale <= 1.0f + 1e-6f);
    assert(scale >= 0.0f - 1e-6f);
  }

  return 0;
}
