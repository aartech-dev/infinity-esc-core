#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace infinity_esc_core {

/** Abstract electrical angle source [rad]. */
class AngleSource {
public:
  virtual ~AngleSource() = default;
  virtual void reset(float theta0_rad = 0.0f) { (void)theta0_rad; }
  virtual float update(float dt_s) = 0;        // returns theta [rad], wraps 0..2π
  virtual float electrical_speed_hz() const = 0;
};

/** Open-loop angle with align-hold + frequency ramp. */
class OpenLoopAngle : public AngleSource {
public:
  struct Config {
    float align_time_s   = 0.25f;   // hold time
    float align_theta    = 0.0f;    // align direction
    float ramp_time_s    = 0.50f;   // time from 0 → f_target
    float f_target_hz    = 200.0f;  // final electrical frequency
  };

  explicit OpenLoopAngle(const Config& cfg = {}) : cfg_(cfg) {}

  void configure(const Config& cfg) { cfg_ = cfg; }
  void reset(float theta0_rad = 0.0f) override {
    t_ = 0.0f; theta_ = wrap_(theta0_rad); fe_hz_ = 0.0f; phase_ = Phase::Align;
  }

  float update(float dt_s) override {
    t_ += std::max(0.0f, dt_s);
    switch (phase_) {
      case Phase::Align:
        theta_ = wrap_(cfg_.align_theta);
        if (t_ >= cfg_.align_time_s) { phase_ = Phase::Ramp; t_ramp_ = 0.0f; }
        break;
      case Phase::Ramp: {
        t_ramp_ += dt_s;
        const float k = std::clamp(t_ramp_ / std::max(1e-6f, cfg_.ramp_time_s), 0.0f, 1.0f);
        fe_hz_ = k * cfg_.f_target_hz;
        theta_ = wrap_(theta_ + 2.0f*3.14159265358979323846f * fe_hz_ * dt_s);
        break;
      }
    }
    return theta_;
  }

  float electrical_speed_hz() const override { return fe_hz_; }
  bool  in_align() const { return phase_ == Phase::Align; }

private:
  enum class Phase : uint8_t { Align, Ramp };
  static inline float wrap_(float th) {
    const float TWO_PI = 6.283185307179586f;
    while (th >= TWO_PI) th -= TWO_PI;
    while (th < 0.0f)   th += TWO_PI;
    return th;
  }

  Config cfg_{};
  Phase  phase_{Phase::Align};
  float  t_{0.0f};
  float  t_ramp_{0.0f};
  float  theta_{0.0f};
  float  fe_hz_{0.0f};
};

} // namespace infinity_esc_core
