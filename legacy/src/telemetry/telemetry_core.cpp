#include "../../include/inf_esc_core/telemetry/telemetry_core.hpp"
#include <cstring>
#include <cstdio>

namespace inf_esc_core {

TelemetryCore::TelemetryCore() = default;

void TelemetryCore::init(drv::UartDriver* uart) {
    _uart = uart;
}

// ---------- CRC HELPERS ----------

std::uint8_t TelemetryCore::computeCRC(const TelemetryFrame& frame) {
    std::uint8_t crc = static_cast<std::uint8_t>(frame.type) ^ frame.length;
    for (std::uint8_t i = 0; i < frame.length; ++i)
        crc ^= frame.payload[i];
    return crc;
}

std::uint8_t TelemetryCore::computeCRC(const TelemetryCommand& cmd) {
    std::uint8_t crc = static_cast<std::uint8_t>(cmd.id) ^ cmd.length;
    for (std::uint8_t i = 0; i < cmd.length; ++i)
        crc ^= cmd.payload[i];
    return crc;
}

// ---------- BASIC FRAME SEND ----------

void TelemetryCore::sendFrame(const TelemetryFrame& frame) {
    if (!_uart) return;
    _uart->tx(static_cast<std::uint8_t>(frame.type));
    _uart->tx(frame.length);
    for (std::uint8_t i = 0; i < frame.length; ++i)
        _uart->tx(frame.payload[i]);
    _uart->tx(frame.crc);
}

void TelemetryCore::sendStatus(inf_esc_core::SafetyState state,
                               float voltage,
                               float current,
                               float temperature) {
    if (!_uart) return;

    TelemetryFrame frame{};
    frame.type = TelemetryFrameType::STATUS;
    frame.length = 1 + 3 * sizeof(float);

    std::uint8_t* p = frame.payload;
    p[0] = static_cast<std::uint8_t>(state);
    std::memcpy(p + 1, &voltage, sizeof(float));
    std::memcpy(p + 1 + sizeof(float), &current, sizeof(float));
    std::memcpy(p + 1 + 2 * sizeof(float), &temperature, sizeof(float));

    frame.crc = computeCRC(frame);
    sendFrame(frame);
}

// ---------- FRAME RECEIVE ----------

bool TelemetryCore::receiveFrame(TelemetryFrame& out) {
    if (!_uart) return false;

    std::uint8_t typeByte, len;
    if (!_uart->rx(typeByte)) return false;
    if (!_uart->rx(len)) return false;

    out.type = static_cast<TelemetryFrameType>(typeByte);
    out.length = len;

    for (std::uint8_t i = 0; i < len; ++i)
        if (!_uart->rx(out.payload[i])) return false;

    if (!_uart->rx(out.crc)) return false;

    return (out.crc == computeCRC(out));
}

// ---------- COMMAND HANDLING ----------

void TelemetryCore::processCommand(const TelemetryCommand& cmd) {
    if (computeCRC(cmd) != cmd.crc) {
        // Invalid CRC, ignore
        return;
    }

    switch (cmd.id) {
    case TelemetryCommandID::PING: {
        const char pong[] = "pong";
        sendResponse(cmd.id, pong, static_cast<std::uint8_t>(sizeof(pong)));
        break;
    }
    case TelemetryCommandID::RESET_SAFETY: {
        const char ack[] = "reset";
        sendResponse(cmd.id, ack, static_cast<std::uint8_t>(sizeof(ack)));
        break;
    }
    case TelemetryCommandID::READ_CONFIG: {
        const char info[] = "cfg-v1";
        sendResponse(cmd.id, info, static_cast<std::uint8_t>(sizeof(info)));
        break;
    }
    case TelemetryCommandID::SET_TARGET: {
        const char ok[] = "ok";
        sendResponse(cmd.id, ok, static_cast<std::uint8_t>(sizeof(ok)));
        break;
    }
    default:
        break;
    }
}

void TelemetryCore::sendResponse(TelemetryCommandID id, const void* data, std::uint8_t len) {
    if (!_uart) return;

    TelemetryResponse resp{};
    resp.id = id;
    resp.length = len;
    std::memcpy(resp.payload, data, len);

    std::uint8_t crc = static_cast<std::uint8_t>(id) ^ len;
    for (std::uint8_t i = 0; i < len; ++i)
        crc ^= resp.payload[i];
    resp.crc = crc;

    _uart->tx(static_cast<std::uint8_t>(resp.id));
    _uart->tx(resp.length);
    for (std::uint8_t i = 0; i < resp.length; ++i)
        _uart->tx(resp.payload[i]);
    _uart->tx(resp.crc);
}

} // namespace inf_esc
