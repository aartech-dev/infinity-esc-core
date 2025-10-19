#include "infinity_esc_core/svpwm.hpp"
#include "infinity_esc_core/hal_stm32.hpp"
#include <algorithm>
#include <cmath>

/**
 * SVPWM implementation:
 *  - Determine sector from alpha/beta.
 *  - Compute T1/T2 based on adjacent vectors.
 *  - Center waveform by splitting T0/2 on both sides.
 *  - Convert to phase on-times, then to [0..1] duties, then map to [-1..+1].
 *
 * DC-bus saturation (TODO #17):
 *  - Linear SVPWM region limit: |Vref| <= Vdc / sqrt(3).
 *  - We expose a limiter that scales the alpha-beta vector to stay in bounds.
 */

namespace {

inline void clamp01(float& x) {
  if (x < 0.0f) x = 0.0f;
  else if (x > 1.0f) x = 1.0f;
}

// Map [0..1] -> [-1..+1]
inline float norm01_to_pm1(float x01) {
  return (x01 * 2.0f) - 1.0f;
}

} // namespace

namespace infinity_esc_core {

void svpwm_modulate(float v_alpha, float v_beta, float vbus,
                    float& out_da, float& out_db, float& out_dc)
{
  // Guard against invalid vbus
  if (vbus <= 1e-6f) {
    out_da = out_db = out_dc = 0.0f;
    return;
  }

  // Normalize the voltage vector to per-unit (relative to Vbus).
  const float x = v_alpha / vbus;
  const float y = v_beta  / vbus;

  // Projections used by SVPWM timing
  constexpr float sqrt3 = 1.7320508075688772f;
  const float tA = y;                         // projection on +β
  const float tB = (sqrt3 * x - y) * 0.5f;    // projection on -60° axis
  const float tC = (-sqrt3 * x - y) * 0.5f;   // projection on +60° axis

  // Sector decision
  uint8_t sector = 0;
  const bool Sa = (tA > 0.0f);
  const bool Sb = (tB > 0.0f);
  const bool Sc = (tC > 0.0f);

  if      (Sa && !Sb &&  Sc) sector = 1;
  else if (Sa &&  Sb && !Sc) sector = 2;
  else if (!Sa && Sb &&  Sc) sector = 3;
  else if (!Sa &&  Sb && !Sc) sector = 4;
  else if ( Sa && !Sb && !Sc) sector = 5;
  else if (!Sa && !Sb &&  Sc) sector = 6;
  else {
    // Near-zero vector: center duties
    out_da = out_db = out_dc = 0.0f;
    return;
  }

  // T1/T2 (normalized timings)
  float T1 = 0.0f, T2 = 0.0f;
  switch (sector) {
    case 1: T1 =  tA; T2 = -tC; break; // V1,V2
    case 2: T1 =  tB; T2 =  tA; break; // V2,V3
    case 3: T1 = -tC; T2 =  tB; break; // V3,V4
    case 4: T1 = -tB; T2 = -tC; break; // V4,V5
    case 5: T1 =  tA; T2 = -tB; break; // V5,V6
    case 6: T1 = -tC; T2 =  tA; break; // V6,V1
    default: T1 = T2 = 0.0f; break;
  }

  if (T1 < 0.0f) T1 = 0.0f;
  if (T2 < 0.0f) T2 = 0.0f;

  float T0 = 1.0f - (T1 + T2);
  if (T0 < 0.0f) T0 = 0.0f;  // no overmodulation here
  const float halfT0 = 0.5f * T0;

  float Ta = 0.5f, Tb = 0.5f, Tc = 0.5f;
  switch (sector) {
    case 1: Ta = halfT0 + T1 + T2; Tb = halfT0 + T2;        Tc = halfT0;         break;
    case 2: Ta = halfT0 + T1;      Tb = halfT0 + T1 + T2;   Tc = halfT0;         break;
    case 3: Ta = halfT0;           Tb = halfT0 + T1 + T2;   Tc = halfT0 + T2;    break;
    case 4: Ta = halfT0;           Tb = halfT0 + T1;        Tc = halfT0 + T1 + T2; break;
    case 5: Ta = halfT0 + T2;      Tb = halfT0;             Tc = halfT0 + T1 + T2; break;
    case 6: Ta = halfT0 + T1 + T2; Tb = halfT0;             Tc = halfT0 + T1;    break;
    default: Ta = Tb = Tc = 0.5f; break;
  }

  clamp01(Ta); clamp01(Tb); clamp01(Tc);
  out_da = norm01_to_pm1(Ta);
  out_db = norm01_to_pm1(Tb);
  out_dc = norm01_to_pm1(Tc);
}

void svpwm_apply(float v_alpha, float v_beta, float vbus)
{
  float da, db, dc;
  svpwm_modulate(v_alpha, v_beta, vbus, da, db, dc);
  infinity::esc::hal::write_pwm(da, db, dc);
}

// -----------------------------------------------------------------------------
// TODO #17: DC-bus saturation (linear region limiter)
// -----------------------------------------------------------------------------
void svpwm_limit_linear(float& inout_alpha, float& inout_beta, float vbus,
                        float* out_scale)
{
  if (out_scale) *out_scale = 0.0f;

  if (vbus <= 1e-6f) {
    inout_alpha = 0.0f;
    inout_beta  = 0.0f;
    return;
  }

  constexpr float SQRT3 = 1.7320508075688772f;
  const float vmax = vbus / SQRT3; // linear SVPWM limit
  const float mag  = std::sqrt(inout_alpha * inout_alpha + inout_beta * inout_beta);

  if (mag <= 1e-12f) {
    if (out_scale) *out_scale = 1.0f; // trivially inside
    return;
  }

  if (mag <= vmax) {
    if (out_scale) *out_scale = 1.0f;
    return; // already inside linear region
  }

  const float k = vmax / mag; // scale <= 1
  inout_alpha *= k;
  inout_beta  *= k;
  if (out_scale) *out_scale = k;
}

void svpwm_modulate_saturated(float v_alpha, float v_beta, float vbus,
                              float& out_da, float& out_db, float& out_dc,
                              float* out_scale)
{
  svpwm_limit_linear(v_alpha, v_beta, vbus, out_scale);
  svpwm_modulate(v_alpha, v_beta, vbus, out_da, out_db, out_dc);
}

void svpwm_apply_saturated(float v_alpha, float v_beta, float vbus,
                           float* out_scale)
{
  float da, db, dc;
  svpwm_modulate_saturated(v_alpha, v_beta, vbus, da, db, dc, out_scale);
  infinity::esc::hal::write_pwm(da, db, dc);
}

} // namespace infinity_esc_core
