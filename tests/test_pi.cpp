#include <cassert>
#include <cmath>
#include <vector>
#include <algorithm>

#include <infinity_esc_core/pi.hpp>

using namespace infinity_esc_core; // PI, PIConfig, AntiWindupMode

// Absolute difference helper
static inline bool approx_abs(float x, float target, float tol) {
  return std::fabs(x - target) <= tol;
}

int main() {
  // Controller configuration consistent with firmware defaults
  PIConfig cfg{
      .kp   = 0.20f,
      .ki   = 150.0f,
      .umin = -1.0f,
      .umax =  1.0f,
      .aw   = AntiWindupMode::BackCalc,
      .kaw  = 100.0f
  };
  PI pi(cfg);

  // Simple first-order discrete plant: y_{k+1} = y_k + alpha * (u_k - y_k)
  const float dt    = 0.0001f; // 100 us
  const float tau   = 0.010f;  // 10 ms
  const float alpha = dt / tau;

  const float r = 1.0f; // unit step
  float y = 0.0f;
  float u = 0.0f;

  const int N = 5000; // 0.5 s at 10 kHz
  std::vector<float> tail_err; tail_err.reserve(N/5);
  std::vector<float> tail_u;   tail_u.reserve(N/5);

  for (int k = 0; k < N; ++k) {
    u = pi.update(r, y, dt);
    const float u_bounded = std::clamp(u, cfg.umin, cfg.umax);
    y = y + alpha * (u_bounded - y);

    if (k >= static_cast<int>(0.8f * N)) {
      tail_err.push_back(r - y);
      tail_u.push_back(u_bounded);
    }

    // Hard sanity checks
    assert(!std::isnan(y));
    assert(std::fabs(y) < 100.0f);
  }

  // Residual error: 80% of tail samples within 0.30
  int small_err_count = 0;
  for (float e : tail_err) if (std::fabs(e) < 0.30f) ++small_err_count;
  const float small_err_ratio = static_cast<float>(small_err_count) / static_cast<float>(tail_err.size());
  assert(small_err_ratio >= 0.80f);

  // Unclamp requirement: at least 70% of tail samples not stuck at clamp
  int unclamped_count = 0;
  const float clamp_mag = 0.98f * std::max(std::fabs(cfg.umin), std::fabs(cfg.umax));
  for (float uu : tail_u) if (std::fabs(uu) <= clamp_mag) ++unclamped_count;
  const float unclamped_ratio = static_cast<float>(unclamped_count) / static_cast<float>(tail_u.size());
  assert(unclamped_ratio >= 0.70f);

  // Mean absolute error bound in tail
  float mae = 0.0f;
  for (float e : tail_err) mae += std::fabs(e);
  mae /= static_cast<float>(tail_err.size());
  assert(mae <= 0.20f);

  // Max absolute error bound in tail
  float max_abs_e = 0.0f;
  for (float e : tail_err) max_abs_e = std::max(max_abs_e, std::fabs(e));
  assert(max_abs_e <= 0.50f);

  return 0;
}
