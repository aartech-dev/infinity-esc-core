#include "infinity_esc_core/telemetry_v2.hpp"
#include <cstdio>

namespace infinity_esc_core {

    /**
     * @brief Serialize a Tlm2Snapshot into a compact ASCII line with "tlm2;" prefix.
     * The sink receives the fully composed line (including trailing newline).
     * Returns bytes written via sink, or -1 on failure.
     */
    int TelemetryV2::write_line(const Tlm2Snapshot& s, const WriteSink& sink) {
        if (!sink) return -1;

        char line[320];
        const int n = std::snprintf(
            line, sizeof(line),
            "tlm2;ok=%u;lat=0x%04X;inst=0x%04X;arm=%u;"
            "v=%.2f;t=%.1f;th=%.4f;fe=%.1f;"
            "iq=%.3f;id=%.3f;vq=%.3f;vd=%.3f;"
            "va=%.3f;vb=%.3f;sv=%.3f;iqm=%.2f;idm=%.2f\n",
            (unsigned)s.safety_ok, (unsigned)s.latched, (unsigned)s.instant, (unsigned)s.armed,
            s.vbus_V, s.temp_C, s.theta_e_rad, s.fe_hz,
            s.iq_ref_A, s.id_ref_A, s.vq_cmd, s.vd_cmd,
            s.v_alpha, s.v_beta, s.svpwm_scale, s.iq_max_A, s.id_max_A);

        if (n <= 0) return -1;
        return sink(line, static_cast<size_t>(n));
    }

} // namespace infinity_esc_core
