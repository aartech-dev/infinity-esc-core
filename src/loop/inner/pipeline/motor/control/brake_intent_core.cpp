/*
 * @file brake_intent_core.cpp
 * @brief Core brake intent: drop-trigger + ramp in ticks.
 *
 * Detects rapid command drops (intent) and ramps braking strength deterministically.
 * Produces brake_strength_q15 in range [0..32767].
 *
 * [placeholder-version: brake_intent_core.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace {
  using inf_esc_core::base::u16;

  static u16 g_prev_command = 0;
  static u16 g_brake_ramp_state = 0;

#ifndef INF_ESC_CORE_BRAKE_DROP_ON_Q15
#define INF_ESC_CORE_BRAKE_DROP_ON_Q15 2048
#endif

#ifndef INF_ESC_CORE_BRAKE_RELEASE_Q15
#define INF_ESC_CORE_BRAKE_RELEASE_Q15 1024
#endif

#ifndef INF_ESC_CORE_BRAKE_RAMP_TICKS
#define INF_ESC_CORE_BRAKE_RAMP_TICKS 24
#endif

  static constexpr u16 kMaxQ15 = 32767;

  static inline u16 step_q15() noexcept {
    const u16 ticks = (INF_ESC_CORE_BRAKE_RAMP_TICKS == 0) ? 1 : static_cast<u16>(INF_ESC_CORE_BRAKE_RAMP_TICKS);
    u16 s = static_cast<u16>(kMaxQ15 / ticks);
    if (s == 0) s = 1;
    return s;
  }

  static inline u16 clamp_q15(u16 v) noexcept {
    return (v > kMaxQ15) ? kMaxQ15 : v;
  }
}

extern "C" {

void inf_esc_core_motor_brake_intent_update(u16 current_q15, u16* strength_out) noexcept {
  if (!strength_out) {
    g_prev_command = current_q15;
    return;
  }

  const bool drop_detected =
      (g_prev_command > current_q15) &&
      static_cast<u16>(g_prev_command - current_q15) > static_cast<u16>(INF_ESC_CORE_BRAKE_DROP_ON_Q15);

  const bool release_detected =
      (current_q15 > static_cast<u16>(g_prev_command + static_cast<u16>(INF_ESC_CORE_BRAKE_RELEASE_Q15)));

  const u16 step = step_q15();

  if (drop_detected || (current_q15 < 512u)) {
    if (g_brake_ramp_state < static_cast<u16>(kMaxQ15 - step)) {
      g_brake_ramp_state = static_cast<u16>(g_brake_ramp_state + step);
    } else {
      g_brake_ramp_state = kMaxQ15;
    }
  }

  if (release_detected || (current_q15 > 4096u)) {
    g_brake_ramp_state = 0;
  }

  g_prev_command = current_q15;
  *strength_out = clamp_q15(g_brake_ramp_state);
}

} // extern "C"
