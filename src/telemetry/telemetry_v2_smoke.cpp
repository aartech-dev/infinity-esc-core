#include "infinity_esc_core/telemetry_v2_smoke.hpp"
#include "infinity_esc_core/telemetry_v2.hpp"

namespace infinity_esc_core {

    bool run_telemetry_v2_smoke(const ::infinity_esc_core::WriteSink& sink) {
        if (!sink) return false;

        Tlm2Snapshot s{};
        s.safety_ok   = true;
        s.latched     = 0x0000;
        s.instant     = 0x0000;
        s.armed       = true;
        s.vbus_V      = 12.0f;
        s.temp_C      = 30.0f;
        s.theta_e_rad = 0.5f;
        s.fe_hz       = 50.0f;
        s.iq_ref_A    = 1.0f;
        s.id_ref_A    = 0.0f;
        s.vq_cmd      = 0.2f;
        s.vd_cmd      = 0.0f;
        s.v_alpha     = 0.1f;
        s.v_beta      = 0.0f;
        s.svpwm_scale = 1.0f;
        s.iq_max_A    = 10.0f;
        s.id_max_A    = 5.0f;

        return TelemetryV2::write_line(s, sink) > 0;
    }

} // namespace infinity_esc_core
