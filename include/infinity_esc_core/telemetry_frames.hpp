#pragma once
#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <functional>

namespace infinity_esc_core {

  // Minimal eCom/Remora-friendly text frames ("key=value;..." + '\n')
  // Writers take a sink: int(const char*, size_t) returning bytes written.

  struct TlmSnapshot {
    // Safety
    bool   safety_ok = true;
    uint16_t safety_latched = 0;   // bitmask (match safety::Fault)
    uint16_t safety_instant = 0;

    // ADC / board
    float vbus_V = 0.0f;
    float temp_C = 0.0f;

    // Current limits (filtered)
    float iq_max_A = 0.0f;
    float id_max_A = 0.0f;
    float scale_T  = 1.0f;
    float scale_V  = 1.0f;

    // Controller refs/outputs (optional fields)
    float iq_ref_A = 0.0f;
    float id_ref_A = 0.0f;
    float vq_cmd   = 0.0f;
    float vd_cmd   = 0.0f;
  };

  using WriteSink = std::function<int(const char*, size_t)>;

  struct TelemetryFrames {
    // Encode one snapshot as a single ASCII line.
    static int write_line(const TlmSnapshot& s, const WriteSink& sink);
    // Compute simple CRC16 (IBM/ANSI) for potential binary frames later.
    static uint16_t crc16_ibm(const uint8_t* data, size_t n);
  };

} // namespace infinity_esc_core
