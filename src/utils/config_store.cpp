// config_store.cpp
#include "infinity_esc_core/config_store.hpp"
#include <cstdint>
#include <cstring>
#include <algorithm>

/* NOTE: All comments in English by project policy. */

#if defined(__has_cpp_attribute)
  #if __has_cpp_attribute(gnu::weak)
    #define WEAK [[gnu::weak]]
  #else
    #define WEAK
  #endif
#elif defined(__GNUC__)
  #define WEAK __attribute__((weak))
#else
  #define WEAK
#endif

namespace infinity_esc_core {

// ---------- CRC32 (poly 0xEDB88320) ----------
static uint32_t crc32(const void* data, size_t n) {
  const auto* p = static_cast<const uint8_t*>(data);
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    crc ^= p[i];
    for (int b = 0; b < 8; ++b) {
      const uint32_t mask = -(crc & 1u);
      crc = (crc >> 1) ^ (0xEDB88320u & mask);
    }
  }
  return ~crc;
}

// ---------- Storage layout ----------
struct Stored {
  EscConfig cfg;
  uint32_t  crc;
};

// Weak hooks for platform persistence (Flash/NVRAM). Provide overrides
// in the board layer if needed. Default: RAM-backed singleton (non-persistent).
extern "C" WEAK
bool platform_cfg_read(Stored& out) {
  static bool   have   = false;
  static Stored shadow{};
  if (!have) return false;
  out = shadow;
  return true;
}

extern "C" WEAK
bool platform_cfg_write(const Stored& in) {
  static bool   have   = false;
  static Stored shadow{};
  shadow = in;
  have = true;
  return true;
}

// ---------- API ----------
EscConfig cfg_defaults() {
  EscConfig d{};
  return d;
}

static void sanitize(EscConfig& c) {
  c.pwm_freq_hz = std::clamp<uint32_t>(c.pwm_freq_hz, 8000, 40000);
  c.deadtime_ns = std::clamp<uint16_t>(c.deadtime_ns, 100, 1000);

  auto order2 = [](float& lo, float& hi, float min_gap) {
    if (hi < lo) std::swap(hi, lo);
    if ((hi - lo) < min_gap) hi = lo + min_gap;
  };
  order2(c.vbus_under_lo, c.vbus_under_hi, 0.1f);
  order2(c.vbus_over_lo,  c.vbus_over_hi,  0.1f);
  order2(c.temp_over_lo,  c.temp_over_hi,  1.0f);

  c.iq_max_base = std::clamp(c.iq_max_base, 1.0f, 100.0f);
  c.id_max_base = std::clamp(c.id_max_base, 0.0f, 50.0f);

  c.f_align_s     = std::clamp(c.f_align_s,   0.05f, 1.0f);
  c.f_ramp_s      = std::clamp(c.f_ramp_s,    0.05f, 2.0f);
  c.fe_target_hz  = std::clamp(c.fe_target_hz, 10.0f, 1000.0f);
}

void cfg_validate(EscConfig& cfg) {
  sanitize(cfg);
}

bool cfg_load(EscConfig& out) {
  Stored st{};
  if (!platform_cfg_read(st)) return false;
  // Validate CRC
  const uint32_t calc = crc32(&st.cfg, sizeof(EscConfig));
  if (calc != st.crc) return false;
  // Check version
  if (st.cfg.version != 1) return false;

  out = st.cfg;
  sanitize(out);
  return true;
}

bool cfg_save(const EscConfig& cfg_in) {
  EscConfig tmp = cfg_in;
  sanitize(tmp);
  Stored st{};
  st.cfg = tmp;
  st.crc = crc32(&st.cfg, sizeof(EscConfig));
  return platform_cfg_write(st);
}

} // namespace infinity_esc_core
