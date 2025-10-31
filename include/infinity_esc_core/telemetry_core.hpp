#pragma once
/**
 * @file telemetry_core.hpp
 * @brief Minimal framed telemetry (TX/RX) for ESC status and commands.
 *
 * This header avoids a hard include dependency on safety.hpp by using a
 * forward declaration of SafetyState from the infinity_esc_core namespace.
 */

#include <cstdint>
#include <cstddef>
#include <cstring>

#include <infinity_esc_core/drivers.hpp>  // drv::UartDriver (tx/rx API)

// Forward declare SafetyState where it actually lives.
// DO NOT include safety.hpp here to keep dependencies light.
namespace infinity_esc_core {
  enum class SafetyState : std::uint8_t;
}

namespace infinity_esc_core {

// Conservative payload sizes; tune as needed.
constexpr std::size_t TELEMETRY_FRAME_MAX_PAYLOAD     = 64;
constexpr std::size_t TELEMETRY_COMMAND_MAX_PAYLOAD   = 64;
constexpr std::size_t TELEMETRY_RESPONSE_MAX_PAYLOAD  = 64;

// -----------------------------------------------------------------------------
// Frame/Command types (wire identifiers)
// -----------------------------------------------------------------------------
enum class TelemetryFrameType : std::uint8_t {
  STATUS = 0x01,
  // Reserve future types
};

enum class TelemetryCommandID : std::uint8_t {
  PING         = 0x10,
  RESET_SAFETY = 0x11,
  READ_CONFIG  = 0x12,
  SET_TARGET   = 0x13,
  // Reserve future commands
};

// -----------------------------------------------------------------------------
// Wire formats
// -----------------------------------------------------------------------------
struct TelemetryFrame {
  TelemetryFrameType type{TelemetryFrameType::STATUS};
  std::uint8_t       length{0};
  std::uint8_t       payload[TELEMETRY_FRAME_MAX_PAYLOAD]{};
  std::uint8_t       crc{0};
};

struct TelemetryCommand {
  TelemetryCommandID id{TelemetryCommandID::PING};
  std::uint8_t       length{0};
  std::uint8_t       payload[TELEMETRY_COMMAND_MAX_PAYLOAD]{};
  std::uint8_t       crc{0};
};

struct TelemetryResponse {
  TelemetryCommandID id{TelemetryCommandID::PING};
  std::uint8_t       length{0};
  std::uint8_t       payload[TELEMETRY_RESPONSE_MAX_PAYLOAD]{};
  std::uint8_t       crc{0};
};

// -----------------------------------------------------------------------------
// Telemetry core
// -----------------------------------------------------------------------------
class TelemetryCore {
public:
  TelemetryCore();

  // Bind transport (raw byte TX/RX). Pass drv::UartDriver* from platform code.
  void init(drv::UartDriver* uart);

  // Simple XOR CRC (must match .cpp implementation).
  static std::uint8_t computeCRC(const TelemetryFrame& frame);
  static std::uint8_t computeCRC(const TelemetryCommand& cmd);

  // Sending
  void sendFrame(const TelemetryFrame& frame);

  // Status frame (SafetyState + 3 floats); SafetyState lives in infinity_esc_core.
  void sendStatus(infinity_esc_core::SafetyState state,
                  float voltage,
                  float current,
                  float temperature);

  // Receiving
  bool receiveFrame(TelemetryFrame& out);

  // Commands
  void processCommand(const TelemetryCommand& cmd);
  void sendResponse(TelemetryCommandID id, const void* data, std::uint8_t len);

private:
  drv::UartDriver* _uart{nullptr};
};

} // namespace infinity::esc
