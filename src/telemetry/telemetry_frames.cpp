#include "infinity_esc_core/telemetry_frames.hpp"
#include <cstdio>
#include <cstring>

namespace infinity_esc_core {

  static int safe_sink(const WriteSink& sink, const char* buf, size_t n) {
    if (!sink) return -1;
    return sink(buf, n);
  }

  int TelemetryFrames::write_line(const TlmSnapshot& s, const WriteSink& sink) {
    // Example line (no spaces):
    // tlm;ok=1;lat=0x0000;inst=0x0000;v=12.10;t=35.2;iqmax=25.0;idmax=5.0;sT=0.98;sV=1.00;iq=0.0;id=0.0;vq=0.02;vd=0.00\n
    char line[256];
    const int n = std::snprintf(
        line, sizeof(line),
        "tlm;ok=%u;lat=0x%04X;inst=0x%04X;v=%.2f;t=%.1f;iqmax=%.2f;idmax=%.2f;sT=%.2f;sV=%.2f;iq=%.3f;id=%.3f;vq=%.3f;vd=%.3f\n",
        static_cast<unsigned>(s.safety_ok),
        static_cast<unsigned>(s.safety_latched),
        static_cast<unsigned>(s.safety_instant),
        s.vbus_V, s.temp_C,
        s.iq_max_A, s.id_max_A, s.scale_T, s.scale_V,
        s.iq_ref_A, s.id_ref_A, s.vq_cmd, s.vd_cmd
    );
    if (n <= 0) return -1;
    const size_t len = static_cast<size_t>(n);
    return safe_sink(sink, line, len);
  }

  // Polynomial 0xA001, init 0xFFFF (IBM)
  uint16_t TelemetryFrames::crc16_ibm(const uint8_t* data, size_t n) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; ++i) {
      crc ^= data[i];
      for (int b = 0; b < 8; ++b) {
        const bool lsb = (crc & 1) != 0;
        crc >>= 1;
        if (lsb) crc ^= 0xA001;
      }
    }
    return crc;
  }

} // namespace infinity_esc_core
