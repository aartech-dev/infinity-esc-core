#pragma once
#include <cstdint>
#include <cstddef>
#include <functional>

namespace infinity_esc_core {

  /** Richer line-based telemetry frame (ASCII), tag "tlm2". */
  struct Tlm2Snapshot {
    // Safety
    bool     safety_ok = true;
    uint16_t latched   = 0;
    uint16_t instant   = 0;
    bool     armed     = false;

    // Board
    float vbus_V = 0.0f;
    float temp_C = 0.0f;

    // Angle & speed
    float theta_e_rad = 0.0f;
    float fe_hz       = 0.0f;

    // Currents/voltages (references + PI outputs)
    float iq_ref_A = 0.0f, id_ref_A = 0.0f;
    float vq_cmd   = 0.0f, vd_cmd   = 0.0f;

    // Inverse Park result for observability
    float v_alpha = 0.0f, v_beta = 0.0f;

    // Saturation info
    float svpwm_scale = 1.0f; // <= 1; linear limiter scale

    // Current limits
    float iq_max_A = 0.0f, id_max_A = 0.0f;
  };

  // Namespace-level sink type (original)
  using WriteSink = std::function<int(const char*, size_t)>;

  struct TelemetryV2 {
    // Backward/forward compatibility alias so both names work:
    using WriteSink = ::infinity_esc_core::WriteSink;

    static int write_line(const Tlm2Snapshot& s, const ::infinity_esc_core::WriteSink& sink);
  };

} // namespace infinity_esc_core
