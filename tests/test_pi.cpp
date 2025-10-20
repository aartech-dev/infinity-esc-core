#include <cassert>
#include <cmath>
#include <algorithm>
#include <infinity_esc_core/pi.hpp>

// Absolute tolerance helper
static inline bool approx_abs(float a, float b, float eps) {
  return std::fabs(a - b) <= eps;
}

int main() {
  using namespace infinity_esc_core;

  // PI with back-calculation anti-windup. Numbers are intentionally "normal".
  PI ctrl({
      .kp   = 0.5f,
      .ki   = 50.0f,
      .umin = -1.0f,
      .umax =  1.0f,
      .aw   = AntiWindupMode::BackCalc,
      .kaw  = 100.0f
  });

  const float dt = 1.0f / 10000.0f; // 10 kHz
  float      y   = 0.0f;

  // --- Phase 1: Drive hard into saturation (build integral & hit clamps) ---
  float y_max = -1e9f, y_min = 1e9f;
  for (int i = 0; i < 4000; ++i) {  // 0.4 s
    y = ctrl.update(1.0f, 0.0f, dt);
    y_max = std::max(y_max, y);
    y_min = std::min(y_min, y);
  }
  // Must have touched the upper clamp (allowing tiny numerical slack)
  assert(y_max >= 0.999f);

  // --- Phase 2: Release to zero input & check unsaturation + decay ---
  // Tolerances are chosen to be robust across discrete implementations.
  bool left_saturation = false;
  float last = y;

  // Track that the output magnitude is trending down over the window.
  int nonincreasing_count = 0;

  // Record the last-window outputs to assert they are comfortably below clamps.
  constexpr int TAIL = 2000; // last 0.2 s
  float tail[TAIL]; int ti = 0;

  for (int i = 0; i < 20000; ++i) { // 2.0 s
    y = ctrl.update(0.0f, 0.0f, dt);

    // Detect leaving a saturation band early in the release
    if (!left_saturation && std::fabs(y) < 0.95f) {
      left_saturation = true;
    }

    // Weak monotonicity: allow small jitter (+0.01) but expect mostly non-increasing magnitude
    if (std::fabs(y) <= std::fabs(last) + 0.01f) {
      ++nonincreasing_count;
    }
    last = y;

    // Collect tail
    if (i >= 20000 - TAIL) {
      tail[ti++] = y;
    }
  }

  // We expect the output to have clearly left saturation at some point
  assert(left_saturation);

  // The magnitude should have been mostly non-increasing during release
  // Require this in at least ~80% of the steps to be robust to jitter
  assert(nonincreasing_count > 16000);

  // Final band requirement: actuator command should be comfortably below clamps
  // in the last tail window. Accept +/-0.3 as a "small" residual for a unit test.
  int small_count = 0;
  for (float i : tail) {
    if (std::fabs(i) < 0.30f) ++small_count;
  }
  // At least 90% of the tail samples should be within +/-0.30
  assert(small_count >= static_cast<int>(0.9f * TAIL));

  // The final sample should also be reasonably small (<= 0.30)
  assert(approx_abs(y, 0.0f, 0.30f));

  return 0;
}
