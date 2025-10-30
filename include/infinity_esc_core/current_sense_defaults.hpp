#pragma once
/**
 * @file current_sense_defaults.hpp
 * @brief Unified API to fetch board-specific (or generic) current sense defaults.
 *
 * NOTE: The type `CurrentSenseConfig` is defined in current_sense.hpp.
 * This header only declares the accessor to avoid duplicate type definitions.
 */

#include "infinity_esc_core/current_sense.hpp"  // owns struct CurrentSenseConfig

namespace infinity_esc_core {

    /**
     * Returns default current-sense configuration.
     * - If board-specific defaults are available, those are used.
     * - Otherwise a safe, generic configuration is returned.
     *
     * The returned reference points to an internal static instance (immutable).
     */
    const CurrentSenseConfig& default_current_sense();

} // namespace infinity_esc_core
