/*
 * @file test_log_compile_ceiling.cpp
 *
 * Verifies the `if constexpr` compile-ceiling behaviour: call sites
 * whose level is below the active INF_ESC_LOG_COMPILE_CEILING are
 * eliminated by the optimiser. The test cannot inspect generated
 * assembly directly from the unit-test binary, but it can assert that
 * a deliberately-too-low call site never reaches the runtime ring —
 * the emit counter stays at zero regardless of runtime filter state.
 *
 * Build is forced to log:compile_warning_up (ceiling = 300) for this
 * binary so DEBUG (100) and INFO (200) call sites are compiled out
 * while WARNING (300)+ are admitted.
 *
 * [placeholder-version: test_log_compile_ceiling.cpp v1]
 */

#define INF_ESC_LOG_COMPILE_CEILING 300u
#define INF_ESC_LOG_SOURCE_ID       0xABCDu
#define INF_ESC_LOG_RAM_BYTES       2048u
#define INF_ESC_LOG_SLOT_BYTES      64u

#include "../../../src/observability/log_ring.cpp"  // pull in production TU
#include <inf_esc_core/observability/api_log.hpp>

#include <cassert>
#include <cstdio>

namespace api = inf_esc_core::observability::api;

extern "C" {
void inf_esc_core_log_test_reset() noexcept;
}

int main() {
    inf_esc_core_log_test_reset();

    // Open every lane in the runtime filter so admit-side does not
    // hide a problem. Ceiling MUST be the active gate.
    api::RuntimeFilter f{};
    f.lane_min_level[0] = 100u;
    f.lane_min_level[1] = 100u;
    f.lane_min_level[2] = 100u;
    f.lane_min_level[3] = 100u;
    f.lane_mask = 0x0F;
    f.trace_sample_period_ticks = 0u;
    inf_esc_core_log_apply_runtime_filter(&f);

    // Below ceiling — compile-out. Emit counter must stay 0.
    INF_ESC_LOG(api::kLevelDebug, api::kLaneLog, nullptr, 0);
    INF_ESC_LOG(api::kLevelInfo,  api::kLaneLog, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneLog) != 0u) {
        std::fprintf(stderr, "[ceiling] DEBUG/INFO emitted despite ceiling 300\n");
        return 1;
    }

    // At ceiling — admitted, must reach the ring.
    INF_ESC_LOG(api::kLevelWarning, api::kLaneLog, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneLog) != 1u) {
        std::fprintf(stderr, "[ceiling] WARNING at ceiling did not emit\n");
        return 2;
    }

    // Above ceiling — admitted.
    INF_ESC_LOG(api::kLevelError, api::kLaneLog, nullptr, 0);
    INF_ESC_LOG(api::kLevelFatal, api::kLaneLog, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneLog) != 3u) {
        std::fprintf(stderr, "[ceiling] above-ceiling calls did not emit\n");
        return 3;
    }

    std::fprintf(stderr, "[ceiling] OK (compile-out at DEBUG/INFO, admit at WARNING+)\n");
    return 0;
}
