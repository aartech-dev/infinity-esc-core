/*
 * @file diag_event.cpp
 * @brief Firmware-domain diagnostic emit into the observability EVENT lane.
 *
 * Lives with observability (not the dependency-light diag object) because it
 * depends on the log ring. Receives the same compile ceiling as the ring via
 * the observability cmake gate, so severity fans out to fixed PSR-3 levels and
 * a fatal-only build strips every non-fatal diag call site.
 *
 * [placeholder-version: diag_event.cpp v1]
 */

// This TU is the diag emitter; stamp its source id before including api_log.
#define INF_ESC_LOG_SOURCE_ID ::inf_esc_core::diag::kDiagEventSourceId

#include <inf_esc_core/diag/api_diag_event.hpp>
#include <inf_esc_core/observability/api_log.hpp>

namespace {

namespace obs = inf_esc_core::observability::api;
namespace dg = inf_esc_core::diag;

using inf_esc_core::base::u8;
using inf_esc_core::base::u16;
using inf_esc_core::base::u32;

inline dg::DiagEventPayload make_payload(u16 code, u8 severity, u32 context) noexcept {
    dg::DiagEventPayload p{};
    p.code = code;
    p.severity = severity;
    p.band = static_cast<u8>(code >> 8);
    p.context = context;
    return p;
}

} // namespace

extern "C" {

void inf_esc_core_diag_event_rev_1() noexcept {}

void inf_esc_core_diag_emit(u16 code, u8 severity, u32 context) noexcept {
    const dg::DiagEventPayload p = make_payload(code, severity, context);
    // Fixed compile-time levels per severity so the ceiling can strip them.
    switch (severity) {
        case dg::kDiagSevFatal:
            INF_ESC_LOG(obs::kLevelFatal, obs::kLaneEvent, &p, sizeof(p));
            break;
        case dg::kDiagSevCritical:
            INF_ESC_LOG(obs::kLevelCritical, obs::kLaneEvent, &p, sizeof(p));
            break;
        case dg::kDiagSevWarning:
            INF_ESC_LOG(obs::kLevelWarning, obs::kLaneEvent, &p, sizeof(p));
            break;
        default:
            INF_ESC_LOG(obs::kLevelInfo, obs::kLaneEvent, &p, sizeof(p));
            break;
    }
}

} // extern "C"
