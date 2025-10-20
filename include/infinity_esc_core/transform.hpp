#pragma once
#include <cmath>

namespace infinity_esc_core {

  /** Clarke transform (abc -> αβ) for balanced 3-phase with i_a+i_b+i_c=0.
   *  Here we accept only two phases (a,b) and infer c = -(a+b). */
  struct Clarke {
    static inline void to_alpha_beta(float i_a, float i_b, float& alpha, float& beta) {
      // alpha = i_a
      // beta  = (i_a + 2*i_b)/√3
      constexpr float INV_SQRT3 = 0.5773502691896258f; // 1/√3
      alpha = i_a;
      beta  = (i_a + 2.0f*i_b) * INV_SQRT3;
    }
  };

  /** Park transform (αβ -> dq) with electrical angle theta [rad]. */
  struct Park {
    static inline void to_dq(float alpha, float beta, float theta, float& d, float& q) {
      const float c = std::cos(theta);
      const float s = std::sin(theta);
      d =  c*alpha + s*beta;
      q = -s*alpha + c*beta;
    }
    /** Inverse Park (dq -> αβ). */
    static inline void inv(float d, float q, float theta, float& alpha, float& beta) {
      const float c = std::cos(theta);
      const float s = std::sin(theta);
      alpha =  c*d - s*q;
      beta  =  s*d + c*q;
    }
  };

} // namespace infinity_esc_core
