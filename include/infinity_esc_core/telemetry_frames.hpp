#pragma once
/**
 * @file telemetry_frames.hpp
 * @brief Minimal eCom/Remora-friendly telemetry frames ("key=value;...\\n").
 *
 * Writers take a sink: int(const char*, size_t) returning bytes written.
 * This header adds optional board metadata fields (board_name, mcu_family)
 * without breaking existing producers/consumers. If producers leave them
 * null, the .cpp resolves sane defaults via board facade.
 */

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <functional>

namespace infinity_esc_core {

  struct TlmSnapshot {
    // ------------------------------------------------------------------
    // Optional board metadata (NEW, backward-compatible):
    // If left nullptr, a writer will resolve defaults from board facade.
    // ------------------------------------------------------------------
    const char* board_name = nullptr;  // e.g. "Remora v1.0"
    const char* mcu_family = nullptr;  // e.g. "AT32F421"

    // Safety
    bool     safety_ok      = true;
    uint16_t safety_latched = 0;   // bitmask (match safety::Fault)
    uint16_t safety_instant = 0;

    // ADC / board
    float vbus_V = 0.0f;
    float temp_C = 0.0f;

    // Current limits (filtered)
    float iq_max_A = 0.0f;
    float id_max_A = 0.0f;
    float scale_T  = 1.0f;
    float scale_V  = 1.0f;

    // Controller refs/outputs (optional fields)
    float iq_ref_A = 0.0f;
    float id_ref_A = 0.0f;
    float vq_cmd   = 0.0f;
    float vd_cmd   = 0.0f;
  };

  using WriteSink = std::function<int(const char*, size_t)>;

  struct TelemetryFrames {
    /**
     * @brief Encode one snapshot as a single ASCII line.
     * Format example:
     *   bn=Remora v1.0;mf=AT32F421;ok=1;sl=0;si=0;v=12.345;t=32.100;iqm=30.0;...
     * Always ends with '\\n'.
     */
    static int write_line(const TlmSnapshot& s, const WriteSink& sink);

    /** @brief CRC16-IBM/ANSI helper (polynomial 0xA001, init 0xFFFF). */
    static uint16_t crc16_ibm(const uint8_t* data, size_t n);
  };

} // namespace infinity_esc_core
