/*
 * @file test_diag_event.cpp
 *
 * Verifies the firmware-domain diagnostic emitter:
 *   - a warning diag lands on the EVENT lane with the mapped PSR-3 level,
 *     the diag source id, and the full payload (code / band / severity /
 *     context) intact in the ring slot.
 *   - severity below the lane threshold is dropped by the runtime filter.
 *
 * Ring + emitter are compiled as separate TUs (see the CMake wiring / the
 * host build flags); this file drives them through the public ABI.
 *
 * [placeholder-version: test_diag_event.cpp v1]
 */

// Force the compile ceiling to DEBUG so every severity path compiles in, then
// pull the emitter + ring into this TU (static lib won't re-supply them).
#define INF_ESC_LOG_COMPILE_CEILING 100u
#define INF_ESC_LOG_RAM_BYTES       2048u
#define INF_ESC_LOG_SLOT_BYTES      64u

#include "../../../src/observability/diag_event.cpp"
#include "../../../src/observability/log_ring.cpp"

#include <inf_esc_core/diag/api_diag_event.hpp>
#include <inf_esc_core/diag/api_diag_codes.hpp>
#include <inf_esc_core/observability/api_log.hpp>

#include <cstdio>
#include <cstring>

namespace obs = inf_esc_core::observability::api;
namespace dg = inf_esc_core::diag;
using inf_esc_core::base::u8;
using inf_esc_core::base::u16;
using inf_esc_core::base::u32;

extern "C" {
void inf_esc_core_log_test_reset() noexcept;
u32 inf_esc_core_log_test_lane_offset(u8 lane) noexcept;
u32 inf_esc_core_log_test_slot_bytes() noexcept;
const u8* inf_esc_core_log_test_storage_ptr() noexcept;
}

int main() {
    inf_esc_core_log_test_reset();

    // Admit EVENT at WARNING+; all lanes enabled.
    obs::RuntimeFilter f{};
    f.lane_min_level[obs::kLaneLog]   = obs::kLevelWarning;
    f.lane_min_level[obs::kLaneEvent] = obs::kLevelWarning;
    f.lane_min_level[obs::kLaneTrace] = 0xFFFFu;
    f.lane_min_level[obs::kLaneState] = 0xFFFFu;
    f.lane_mask = 0x0F;
    inf_esc_core_log_apply_runtime_filter(&f);

    // Info severity is below WARNING -> dropped.
    inf_esc_core_diag_emit(dg::kDiagInputSignalLost, dg::kDiagSevInfo, 0u);
    if (inf_esc_core_log_emit_total(obs::kLaneEvent) != 0u) {
        std::fprintf(stderr, "[diag-event] info admitted despite WARNING threshold\n");
        return 1;
    }

    // Warning severity -> admitted onto EVENT.
    inf_esc_core_diag_emit(dg::kDiagSafetyOverCurrent, dg::kDiagSevWarning, 0x1234u);
    if (inf_esc_core_log_emit_total(obs::kLaneEvent) != 1u) {
        std::fprintf(stderr, "[diag-event] warning not admitted (got %u)\n",
                     inf_esc_core_log_emit_total(obs::kLaneEvent));
        return 2;
    }

    // Inspect the EVENT slot: envelope + payload.
    const u32 off = inf_esc_core_log_test_lane_offset(obs::kLaneEvent);
    const u32 slot_bytes = inf_esc_core_log_test_slot_bytes();
    const u8* slot = inf_esc_core_log_test_storage_ptr() + off * slot_bytes;

    obs::EnvelopeHeader hdr{};
    std::memcpy(&hdr, slot, sizeof(hdr));
    if (hdr.level != obs::kLevelWarning || hdr.lane != obs::kLaneEvent
        || hdr.source_id != dg::kDiagEventSourceId
        || hdr.payload_len != sizeof(dg::DiagEventPayload)) {
        std::fprintf(stderr, "[diag-event] envelope fields wrong (level=%u src=0x%04X len=%u)\n",
                     hdr.level, hdr.source_id, hdr.payload_len);
        return 3;
    }

    dg::DiagEventPayload p{};
    std::memcpy(&p, slot + sizeof(hdr), sizeof(p));
    if (p.code != dg::kDiagSafetyOverCurrent || p.band != dg::kBandSafety
        || p.severity != dg::kDiagSevWarning || p.context != 0x1234u) {
        std::fprintf(stderr, "[diag-event] payload wrong (code=0x%04X band=0x%02X sev=%u ctx=%u)\n",
                     p.code, p.band, p.severity, p.context);
        return 4;
    }

    std::fprintf(stderr, "[diag-event] OK (severity->level map + payload + filter drop)\n");
    return 0;
}
