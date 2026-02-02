#include <cassert>
#include <cstddef>

#include <../include/inf_esc_core/telemetry/telemetry_frames.hpp>
#include <inf_esc_core/telemetry_v2.hpp>
#include <../include/inf_esc_core/safety/safety.hpp>

// ---------------------------------------------------------------------
// Non-capturing sinks: compatible with both std::function and raw fn ptrs
// ---------------------------------------------------------------------
static int g_bytes_v1 = 0;
static int g_bytes_v2 = 0;

static int sink_v1(const char* data, size_t n) {
  (void)data;
  g_bytes_v1 += static_cast<int>(n);
  return static_cast<int>(n);
}

static int sink_v2(const char* data, size_t n) {
  (void)data;
  g_bytes_v2 += static_cast<int>(n);
  return static_cast<int>(n);
}

// ---------------------------------------------------------------------
// Basic smoke test for Telemetry v1 and v2 frame generation.
// Verifies encoding completes and returns positive byte counts.
// ---------------------------------------------------------------------
int main() {
  using namespace inf_esc_core;

  // -------------------- Telemetry v1 --------------------
  TlmSnapshot s1{};
  s1.safety_ok      = true;
  s1.safety_latched = 0x0001;
  s1.safety_instant = 0x0000;
  s1.vbus_V         = 12.3f;
  s1.temp_C         = 31.5f;
  s1.iq_max_A       = 10.0f;
  s1.id_max_A       = 5.0f;
  s1.scale_T        = 0.95f;
  s1.scale_V        = 0.90f;
  s1.iq_ref_A       = 1.2f;
  s1.id_ref_A       = 0.0f;
  s1.vq_cmd         = 0.3f;
  s1.vd_cmd         = 0.0f;

  const int n1 = TelemetryFrames::write_line(s1, sink_v1);
  assert(n1 > 0);
  assert(g_bytes_v1 >= n1); // at least n1 bytes counted

  // -------------------- Telemetry v2 --------------------
  Tlm2Snapshot s2{};
  s2.safety_ok   = true;
  s2.latched     = 0x0001;
  s2.instant     = 0x0000;
  s2.armed       = true;
  s2.vbus_V      = 12.3f;
  s2.temp_C      = 30.0f;
  s2.theta_e_rad = 1.0f;
  s2.fe_hz       = 50.0f;
  s2.iq_ref_A    = 1.0f;
  s2.id_ref_A    = 0.0f;
  s2.vq_cmd      = 0.2f;
  s2.vd_cmd      = 0.0f;
  s2.v_alpha     = 0.0f;
  s2.v_beta      = 0.0f;
  s2.svpwm_scale = 1.0f;
  s2.iq_max_A    = 10.0f;
  s2.id_max_A    = 5.0f;

  const int n2 = TelemetryV2::write_line(s2, sink_v2);
  assert(n2 > 0);
  assert(g_bytes_v2 >= n2);

  return 0;
}
