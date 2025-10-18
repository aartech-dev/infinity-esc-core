#pragma once
/**
 * @file telemetry_core.hpp
 * @brief Telemetry abstraction layer for UART / CAN / other links.
 */

#include <cstdint>
#include "infinity_esc_core/drivers.hpp"
#include "infinity_esc_core/safety.hpp"
#include "infinity_esc_core/config.hpp"

namespace infinity::esc {

  /** Telemetry frame type identifiers */
  enum class TelemetryFrameType : uint8_t {
    STATUS = 0x01,   ///< General ESC status
    MEASURE = 0x02,  ///< Current / voltage / temperature data
    CONFIG = 0x03,   ///< Configuration or command exchange
    TEXT = 0x04      ///< Human-readable debug text
};

  /** Simple packed frame structure */
  struct TelemetryFrame {
    TelemetryFrameType type;
    uint8_t length;
    uint8_t payload[32];
    uint8_t crc;
  };

  /**
   * @class TelemetryCore
   * @brief Abstracts the physical communication and provides a simple framing layer.
   */
  class TelemetryCore {
  public:
    TelemetryCore();

    /** Initialize telemetry with driver instance. */
    void init(drv::UartDriver* uart);

    /** Send a single frame (adds CRC). */
    void sendFrame(const TelemetryFrame& frame);

    /** Send ESC status frame (state, voltage, current, temp). */
    void sendStatus(const SafetyState state,
                    float voltage,
                    float current,
                    float temperature);

    /** Poll UART for received frames. */
    bool receiveFrame(TelemetryFrame& out);

  private:
    drv::UartDriver* _uart{nullptr};

    /** Compute simple XOR checksum for frame integrity. */
    static uint8_t computeCRC(const TelemetryFrame& frame);
  };

}  // namespace infinity::esc
