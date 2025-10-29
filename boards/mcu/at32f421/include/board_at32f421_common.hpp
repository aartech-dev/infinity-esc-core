#pragma once
/**
 * @file board_at32f421_common.hpp
 * @brief Minimal MCU-level init facade for AT32F421 family.
 *
 * This header only provides a small, header-only shim so the IDE and
 * host/CI builds have a resolvable symbol. On real firmware builds,
 * vendor/CMSIS SystemInit from C startup takes care of clocks, etc.
 */

#include <cstdint>

namespace infinity::esc::mcu::at32f421 {

    /**
     * @brief Lightweight MCU init used by board facade.
     *
     * On host builds this is a no-op. On embedded builds, startup code
     * (startup_at32f421.c / system_at32f421.c) sets up VTOR/clocks.
     */
    inline void init_mcu() {
        // No-op for host/CI builds. Embedded startup handles real init.
    }

    /** Optional: expose a readable MCU family string. */
    inline const char* family_name() { return "AT32F421"; }

} // namespace infinity::esc::mcu::at32f421

/* Marker macro for board_common.hpp to know init_mcu() exists. */
#define INFINITY_ESC_HAS_AT32F421_INIT 1
