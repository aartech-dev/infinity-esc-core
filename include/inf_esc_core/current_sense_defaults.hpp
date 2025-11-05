#pragma once
/**
 * @file current_sense_defaults.hpp
 * @brief Unified accessor for board/generic current-sense defaults.
 *
 * NOTE: The type `CurrentSenseConfig` is defined in current_sense.hpp.
 * This header only declares the accessor to avoid duplicate type definitions.
 */

#include <inf_esc_core/current_sense.hpp>  // defines CurrentSenseConfig

namespace inf_esc_core {

/**
 * Returns a read-only default current-sense configuration.
 * - In host builds (and when board data is unavailable) this returns a safe,
 *   generic configuration suitable for tests and simulations.
 * - On embedded targets, board code may override these values.
 */
const CurrentSenseConfig& default_current_sense();

/**
 * Backward-compatibility shim for pre-v1.1 code/tests.
 * Historically returned by value; keep that contract to avoid churn.
 */
CurrentSenseConfig board_current_sense_defaults();

} // namespace inf_esc_core
