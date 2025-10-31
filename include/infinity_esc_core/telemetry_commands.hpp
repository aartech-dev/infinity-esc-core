#pragma once
/**
 * @file telemetry_commands.hpp
 * @brief Command and response framing used by TelemetryCore.
 */

#include <cstdint>

namespace infinity_esc_core {

  /** Command opcodes used for communication */
  enum class TelemetryCommandID : uint8_t {
    NOP          = 0x00,  ///< No operation
    READ_CONFIG  = 0x10,  ///< Request current configuration
    RESET_SAFETY = 0x11,  ///< Clear active fault and recover
    SET_TARGET   = 0x12,  ///< Set new torque/speed target
    PING         = 0x13   ///< Connectivity test
};

  /** Generic command frame */
  struct TelemetryCommand {
    TelemetryCommandID id;
    uint8_t length;
    uint8_t payload[24];
    uint8_t crc;
  };

  /** Generic response frame */
  struct TelemetryResponse {
    TelemetryCommandID id;
    uint8_t length;
    uint8_t payload[24];
    uint8_t crc;
  };

}  // namespace infinity::esc
