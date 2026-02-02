#include <cassert>
#include <cstdint>
#include <cstring>

#include <../include/inf_esc_core/telemetry/telemetry_core.hpp>
#include <../include/inf_esc_core/safety/safety.hpp>

// Minimal tx-only smoke helper. UartDriver's methods are non-virtual, so we
// don't rely on overriding here; the goal is just to exercise code paths.
namespace inf_esc_core::drv {
  struct UartDriverMock : UartDriver {
    uint8_t last = 0;           // simple side effect accumulator
    void tx(uint8_t b) { last ^= b; }   // shadowing (not override)
    bool rx(uint8_t&) { return false; } // unused here
  };
} // namespace inf_esc::drv

int main() {
  using namespace inf_esc_core;

  TelemetryCore tlm;
  drv::UartDriverMock mock;
  tlm.init(&mock);

  // ---- Frame CRC ----
  TelemetryFrame f{};
  f.type   = TelemetryFrameType::STATUS;
  f.length = 3;
  f.payload[0] = 0x11;
  f.payload[1] = 0x22;
  f.payload[2] = 0x33;

  f.crc = TelemetryCore::computeCRC(f);
  const uint8_t expect_f_crc =
      static_cast<uint8_t>(f.type) ^ f.length ^ 0x11 ^ 0x22 ^ 0x33;
  assert(f.crc == expect_f_crc);

  // Smoke: must not crash
  tlm.sendFrame(f);

  // ---- Command CRC ----
  TelemetryCommand cmd{};
  cmd.id     = TelemetryCommandID::PING;
  cmd.length = 3;
  cmd.payload[0] = 0x11;
  cmd.payload[1] = 0x22;
  cmd.payload[2] = 0x33;

  cmd.crc = TelemetryCore::computeCRC(cmd);
  const uint8_t expect_cmd_crc =
      static_cast<uint8_t>(cmd.id) ^ cmd.length ^ 0x11 ^ 0x22 ^ 0x33;
  assert(cmd.crc == expect_cmd_crc);

  // Smoke: processCommand should be safe
  tlm.processCommand(cmd);

  // ---- sendStatus smoke path (SafetyState is defined in safety.hpp) ----
  tlm.sendStatus(static_cast<inf_esc_core::SafetyState>(0),
                 12.0f, 0.5f, 30.0f);

  return 0;
}
