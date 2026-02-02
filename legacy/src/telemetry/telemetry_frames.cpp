#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cstdarg>
#include "../../include/inf_esc_core/telemetry/telemetry_frames.hpp"

// Pull board defaults when snapshot doesn't specify explicit metadata.
#include "boards/board_common.hpp"

namespace inf_esc_core {

namespace {
  // Small helper to append formatted text into a buffer safely.
  inline int append_snprintf(char* dst, size_t cap, size_t& len, const char* fmt, ...) {
    if (len >= cap) return 0;
    va_list args;
    va_start(args, fmt);
    int w = std::vsnprintf(dst + len, cap - len, fmt, args);
    va_end(args);
    if (w < 0) return 0;
    size_t write = static_cast<size_t>(w);
    if (len + write > cap) write = cap - len; // clamp
    len += write;
    return static_cast<int>(write);
  }
}

int TelemetryFrames::write_line(const TlmSnapshot& s, const WriteSink& sink) {
  // Resolve metadata defaults if fields are not provided by the producer.
  //const char* bn = s.board_name ? s.board_name : board::board_name();
  //const char* mf = s.mcu_family ? s.mcu_family : board::mcu_family();
  const char* bn = s.board_name ? s.board_name : board::board_name();
  const char* mf = s.mcu_family ? s.mcu_family : board::mcu_family();

  // Compose a line into a local buffer.
  // Typical lines are < 256 bytes; we reserve headroom for future keys.
  char buf[512];
  size_t len = 0;

  // Metadata first (safe for legacy parsers: unknown keys can be ignored).
  append_snprintf(buf, sizeof(buf), len, "bn=%s;", bn ? bn : "unknown");
  append_snprintf(buf, sizeof(buf), len, "mf=%s;", mf ? mf : "unknown");

  // Safety
  append_snprintf(buf, sizeof(buf), len, "ok=%d;",   s.safety_ok ? 1 : 0);
  append_snprintf(buf, sizeof(buf), len, "sl=%u;",   static_cast<unsigned>(s.safety_latched));
  append_snprintf(buf, sizeof(buf), len, "si=%u;",   static_cast<unsigned>(s.safety_instant));

  // Board / ADC
  append_snprintf(buf, sizeof(buf), len, "v=%.3f;",  static_cast<double>(s.vbus_V));
  append_snprintf(buf, sizeof(buf), len, "t=%.3f;",  static_cast<double>(s.temp_C));

  // Limits & scales
  append_snprintf(buf, sizeof(buf), len, "iqm=%.3f;", static_cast<double>(s.iq_max_A));
  append_snprintf(buf, sizeof(buf), len, "idm=%.3f;", static_cast<double>(s.id_max_A));
  append_snprintf(buf, sizeof(buf), len, "sT=%.3f;",  static_cast<double>(s.scale_T));
  append_snprintf(buf, sizeof(buf), len, "sV=%.3f;",  static_cast<double>(s.scale_V));

  // Controller refs/outputs
  append_snprintf(buf, sizeof(buf), len, "iqr=%.3f;", static_cast<double>(s.iq_ref_A));
  append_snprintf(buf, sizeof(buf), len, "idr=%.3f;", static_cast<double>(s.id_ref_A));
  append_snprintf(buf, sizeof(buf), len, "vq=%.3f;",  static_cast<double>(s.vq_cmd));
  append_snprintf(buf, sizeof(buf), len, "vd=%.3f;",  static_cast<double>(s.vd_cmd));

  // Newline terminator required by line-oriented readers.
  append_snprintf(buf, sizeof(buf), len, "\n");

  // Write out via sink
  return sink(buf, len);
}

uint16_t TelemetryFrames::crc16_ibm(const uint8_t* data, size_t n) {
  uint16_t crc = 0xFFFFu;
  for (size_t i = 0; i < n; ++i) {
    crc ^= static_cast<uint16_t>(data[i]);
    for (int b = 0; b < 8; ++b) {
      if (crc & 0x0001u) {
        crc = (crc >> 1) ^ 0xA001u;
      } else {
        crc = (crc >> 1);
      }
    }
  }
  return crc;
}

} // namespace inf_esc_core
