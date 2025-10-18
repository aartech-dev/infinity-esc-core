#include "infinity_esc_core/telemetry_core.hpp"
#include <cstring>
#include <cstdio>

namespace infinity::esc {

  TelemetryCore::TelemetryCore() = default;

  void TelemetryCore::init(drv::UartDriver* uart) {
    _uart = uart;
  }

  uint8_t TelemetryCore::computeCRC(const TelemetryFrame& frame) {
    uint8_t crc = static_cast<uint8_t>(frame.type) ^ frame.length;
    for (uint8_t i = 0; i < frame.length; ++i)
      crc ^= frame.payload[i];
    return crc;
  }

  void TelemetryCore::sendFrame(const TelemetryFrame& frame) {
    if (!_uart) return;
    _uart->tx(static_cast<uint8_t>(frame.type));
    _uart->tx(frame.length);
    for (uint8_t i = 0; i < frame.length; ++i)
      _uart->tx(frame.payload[i]);
    _uart->tx(frame.crc);
  }

  void TelemetryCore::sendStatus(const SafetyState state,
                                 float voltage,
                                 float current,
                                 float temperature) {
    if (!_uart) return;

    TelemetryFrame frame{};
    frame.type = TelemetryFrameType::STATUS;
    frame.length = 1 + sizeof(float) * 3;

    uint8_t* p = frame.payload;
    p[0] = static_cast<uint8_t>(state);
    std::memcpy(p + 1, &voltage, sizeof(float));
    std::memcpy(p + 1 + sizeof(float), &current, sizeof(float));
    std::memcpy(p + 1 + 2 * sizeof(float), &temperature, sizeof(float));

    frame.crc = computeCRC(frame);

    sendFrame(frame);
  }

  bool TelemetryCore::receiveFrame(TelemetryFrame& out) {
    if (!_uart) return false;

    uint8_t typeByte, len;
    if (!_uart->rx(typeByte)) return false;
    if (!_uart->rx(len)) return false;

    out.type = static_cast<TelemetryFrameType>(typeByte);
    out.length = len;

    for (uint8_t i = 0; i < len; ++i) {
      if (!_uart->rx(out.payload[i])) return false;
    }

    if (!_uart->rx(out.crc)) return false;

    return (out.crc == computeCRC(out));
  }

}  // namespace infinity::esc
