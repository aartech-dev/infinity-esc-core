#pragma once
/**
 * @file fet_profile_api.hpp
 * @brief Generic FET profile API surface for ESC Core (board-supplied data).
 *
 * Core does not ship any board-specific profiles. A board overlay may provide
 * an implementation header that defines inf_esc_board::fet::get_params().
 * This header only exposes the parameter struct and a thin indirection.
 *
 * All comments are in English.
 */

#include <cstdint>

namespace inf_esc_core::fet {

// Parameter pack used by thermal/current estimators.
// Boards are free to ignore fields they do not use.
struct Params {
    float  vdss_V{};          // Drain-Source voltage rating
    float  id_cont_A{};       // Continuous current (25°C)
    float  vgs_max_V{};       // Max ±Vgs

    // Static losses
    float  rds_on_10V_mOhm{};
    float  rds_on_45V_mOhm{};

    // Dynamic charge / caps (typical)
    float  qg_nC{};
    float  qgd_nC{};
    float  ciss_pF{};
    float  coss_pF{};
    float  crss_pF{};

    // Thermal
    float  rth_jc_C_per_W{};
    float  rth_ja_C_per_W{};

    // Meta
    const char* package{};
    const char* note{};
};

// Forward declaration: board layer may provide this in its own namespace.
namespace board_hook {
// If a board header is included before use, this will be ODR-defined there.
const Params* get_params_by_name(const char* /*part_name*/);
}

// Generic lookup by part name (ASCII key). Returns nullptr if unknown.
inline const Params* find(const char* part_name) {
    return board_hook::get_params_by_name(part_name);
}

} // namespace inf_esc_core::fet
