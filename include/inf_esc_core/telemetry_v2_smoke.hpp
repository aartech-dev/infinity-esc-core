#pragma once
// ESCCORE-133: Telemetry v2 smoke helper
#include "inf_esc_core/telemetry_v2.hpp"

namespace inf_esc_core {

    // Use the namespace-level WriteSink type explicitly.
    bool run_telemetry_v2_smoke(const ::inf_esc_core::WriteSink& sink);

} // namespace inf_esc_core
