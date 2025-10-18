#pragma once
/**
 * @file telemetry_core.hpp
 * @brief Telemetry abstraction layer for UART / CAN / other links,
 *        including command/response framing and CRC validation.
 */

#include <cstdint>
#include "infinity_esc_core/drivers.hpp"
#include "infinity_esc_core/safety.hpp"
#include "infinity_esc_core/config.hpp"

namespace infinity::esc {

/** Telemetry frame types */
enum class TelemetryFrameType : uint8_t {
    STATUS  = 0x01,  ///< ESC status frame
    MEASURE = 0x02,  ///< Current/voltage/temp readings
    CONFIG  = 0x03,  ///< Config exchange
    TEXT    = 0x04   ///< Human-readable message
};

/** Command identifiers */
enum class TelemetryCommandID : uint8_t {
    NOP          = 0x00,
    READ_CONFIG  = 0x10,
    RESET_SAFETY = 0x11,
    SET_TARGET   = 0x12,
    PING         = 0x13
};

/** Basic telemetry frame */
struct TelemetryFrame {
    TelemetryFrameType type;
    uint8_t length;
    uint8_t payload[32];
    uint8_t crc;
};

/** Command frame structure */
struct TelemetryCommand {
    TelemetryCommandID id;
    uint8_t length;
    uint8_t payload[24];
    uint8_t crc;
};

/** Response frame structure */
struct TelemetryResponse {
    TelemetryCommandID id;
    uint8_t length;
    uint8_t payload[24];
    uint8_t crc;
};

/**
 * @class TelemetryCore
 * @brief High-level telemetry interface and command processor.
 */
class TelemetryCore {
public:
    TelemetryCore();

    /** Initialize telemetry with UART driver instance. */
    void init(drv::UartDriver* uart);

    /** Send a generic telemetry frame. */
    void sendFrame(const TelemetryFrame& frame);

    /** Send ESC status (state, voltage, current, temp). */
    void sendStatus(SafetyState state,
                    float voltage,
                    float current,
                    float temperature);

    /** Try to receive a telemetry frame (non-blocking). */
    bool receiveFrame(TelemetryFrame& out);

    /** Process a telemetry command (PING, RESET_SAFETY, etc.). */
    void processCommand(const TelemetryCommand& cmd);

    /** Send a generic response to a command. */
    void sendResponse(TelemetryCommandID id, const void* data, uint8_t len);

private:
    drv::UartDriver* _uart{nullptr};

    static uint8_t computeCRC(const TelemetryFrame& frame);
    static uint8_t computeCRC(const TelemetryCommand& cmd);
};

} // namespace infinity::esc
