#pragma once
/**
 * @file fet_profiles_remora.hpp
 * @brief Remora family FET profiles (AP90N03Q, AON7418, TPN1R603PL, JMSL0302AU).
 *
 * Derived from the Remora hardware table (Oct 2024). Typical values only.
 * All comments are in English.
 */

#include <cstring>
#include <inf_esc_core/hw/fet_profile_api.hpp>

namespace inf_esc::board::remora::fet {
using inf_esc_core::fet::Params;

// Concrete parameter definitions
inline constexpr Params AP90N03Q {
    30.0f, 90.0f, 20.0f,
    4.2f, 7.0f,
    42.0f, 14.0f, 2200.0f, 400.0f, 200.0f,
    1.2f, 50.0f,
    "DFN5x6", "Original output MOSFET (Remora v1.0)"
};

inline constexpr Params AON7418 {
    30.0f, 90.0f, 20.0f,
    1.7f, 2.8f,
    65.0f, 21.0f, 4200.0f, 800.0f, 280.0f,
    1.0f, 45.0f,
    "DFN5x6", "Original reverse-polarity FET (Remora v1.0)"
};

inline constexpr Params TPN1R603PL {
    30.0f, 100.0f, 20.0f,
    1.6f, 2.5f,
    41.0f, 13.0f, 3000.0f, 600.0f, 200.0f,
    1.1f, 40.0f,
    "SOP Advance", "Remora 1.1 output & reverse polarity"
};

inline constexpr Params JMSL0302AU {
    30.0f, 100.0f, 20.0f,
    1.5f, 2.9f,
    39.0f, 12.0f, 2800.0f, 580.0f, 190.0f,
    1.0f, 40.0f,
    "DFN5x6", "Remora 1.2 optimal cost/performance FET"
};

// Small helper for name→Params mapping
inline const Params* by_name(const char* s) {
    if (!s) return nullptr;
    if (std::strcmp(s, "AP90N03Q")   == 0) return &AP90N03Q;
    if (std::strcmp(s, "AON7418")    == 0) return &AON7418;
    if (std::strcmp(s, "TPN1R603PL") == 0) return &TPN1R603PL;
    if (std::strcmp(s, "JMSL0302AU") == 0) return &JMSL0302AU;
    return nullptr;
}

} // namespace inf_esc::board::remora::fet

// Bind into core’s generic hook
namespace inf_esc_core::fet::board_hook {
inline const Params* get_params_by_name(const char* part_name) {
    return ::inf_esc::board::remora::fet::by_name(part_name);
}
} // namespace inf_esc_core::fet::board_hook
