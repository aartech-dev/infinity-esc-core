#pragma once
/**
 * @file board_info.hpp
 * @brief Thin facade to expose board/mcu metadata to core & telemetry.
 *
 * Prefer using this header from application code. Internally, we wrap the
 * board-local metadata provided under boards/* (board_common.hpp).
 */

#include <cstdint>

namespace infinity_esc_core {

    struct BoardInfo {
        const char* name        = "unknown";
        const char* family      = "unknown";
        uint32_t    pwm_freq_hz = 0;
        uint16_t    deadtime_ns = 0;
    };

    /** Canonical board name (e.g. "Remora v1.0" or "Remora v1.2"). */
    const char* board_name();

    /** MCU family (e.g. "AT32F421", "STM32G4"). */
    const char* mcu_family();

    /** Full metadata snapshot. */
    BoardInfo board_info();

} // namespace infinity_esc_core
