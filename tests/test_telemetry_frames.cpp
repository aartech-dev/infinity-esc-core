#include <cassert>
#include <string>

#include <infinity_esc_core/telemetry_frames.hpp>
#include <infinity_esc_core/telemetry_v2.hpp>
#include <infinity_esc_core/safety.hpp>

// This test validates that TelemetryFrames::write_line and TelemetryV2::write_line
// serialize snapshots into a provided sink function without crashing and with
// non-empty output.

int main() {
  using namespace infinity_esc_core;

  // Simple collecting sink: matches (const char*, size_t) signature
  std::string out1, out2;
  auto sink1 = [&](const char* data, size_t n) { out1.append(data, n); };
  auto sink2 = [&](const char* data, size_t n) { out2.append(data, n); };

  // v1 snapshot
  TlmSnapshot s1{};
  s1.safety_ok       = true;
  s1.safety_latched  = 0;
  s1.safety_instant  = 0;
  s1.vbus_V          = 12.3f;
  s1.temp_C          = 31.5f;
  s1.iq_max_A        = 10.0f;
  s1.id_max_A        = 5.0f;
  s1.scale_T         = 1.0f;
  s1.scale_V         = 1.0f;
  s1.iq_ref_A        = 0.0f;
  s1.id_ref_A        = 0.0f;
  s1.vq_cmd          = 0.0f;
  s1.vd_cmd          = 0.0f;

  TelemetryFrames::write_line(s1, sink1);
  assert(!out1.empty());           // must have produced some text
  assert(out1.find('\n') != std::string::npos); // likely ends with newline

  // v2 snapshot
  Tlm2Snapshot s2{};
  s2.safety_ok   = true;
  s2.latched     = 0;
  s2.instant     = 0;
  s2.armed       = false;
  s2.vbus_V      = 12.3f;
  s2.temp_C      = 31.5f;
  s2.theta_e_rad = 0.42f;
  s2.fe_hz       = 50.0f;
  s2.iq_ref_A    = 0.1f;
  s2.id_ref_A    = 0.0f;
  s2.vq_cmd      = 0.2f;
  s2.vd_cmd      = 0.0f;
  s2.v_alpha     = 0.0f;
  s2.v_beta      = 0.0f;
  s2.svpwm_scale = 1.0f;
  s2.iq_max_A    = 10.0f;
  s2.id_max_A    = 5.0f;

  TelemetryV2::write_line(s2, sink2);
  assert(!out2.empty());
  assert(out2.find('\n') != std::string::npos);

  return 0;
}
