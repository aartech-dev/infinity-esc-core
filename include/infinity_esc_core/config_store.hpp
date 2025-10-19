#pragma once
#include <cstdint>
#include <cstddef>

namespace infinity_esc_core {

  /** Persistent configuration block stored with CRC32. */
  struct EscConfig {
    // Versioning
    uint16_t version = 1;
    uint16_t reserved = 0;

    // PWM/Gate
    uint32_t pwm_freq_hz = 20000;
    uint16_t deadtime_ns = 300;

    // Safety
    float vbus_over_hi  = 16.5f, vbus_over_lo  = 16.0f;
    float vbus_under_lo = 6.0f,  vbus_under_hi = 6.5f;
    float temp_over_hi  = 95.0f, temp_over_lo  = 85.0f;

    // Current limiting
    float iq_max_base = 25.0f;
    float id_max_base = 5.0f;

    // SVPWM / control
    float f_align_s   = 0.25f;     // align duration
    float f_ramp_s    = 0.50f;     // ramp duration
    float fe_target_hz= 200.0f;    // open-loop electrical Hz target
  };

  /** Default config (compile-time constants). */
  EscConfig cfg_defaults();

  /** Load from persistent storage. Returns true if valid CRC and version. */
  bool cfg_load(EscConfig& out);

  /** Save to persistent storage (updates CRC). Returns true on success. */
  bool cfg_save(const EscConfig& cfg);

  /** Validate fields and clamp to safe ranges. */
  void cfg_validate(EscConfig& cfg);

} // namespace infinity_esc_core
