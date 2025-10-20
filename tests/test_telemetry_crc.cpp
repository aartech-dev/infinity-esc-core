#include <cassert>
#include <cstdint>
#include <cstring>

#include <infinity_esc_core/telemetry_core.hpp>
#include <infinity_esc_core/safety.hpp>

// Minimal UartDriver mock (TX-only path used by this test)
namespace infinity::esc::drv {
  struct UartDriverMock : UartDriver {
    uint8_t last = 0;
    // Do not use 'override' here to avoid signature mismatch issues
    void tx(uint8_t b) { last ^= b; }   // simple side effect for smoke testing
    bool rx(uint8_t&) { return false; } // RX is unused in this test
  };
} // namespace infinity::esc::drv

int main() {
  using namespace infinity::esc;

  TelemetryCore tlm;
  drv::UartDriverMock mock;
  tlm.init(&mock);

  // --- CRC test on a public TelemetryCommand ---
  TelemetryCore::TelemetryCommand cmd{};
  cmd.id     = TelemetryCore::TelemetryCommandID::PING;
  cmd.length = 3;
  cmd.payload[0] = 0x11;
  cmd.payload[1] = 0x22;
  cmd.payload[2] = 0x33;

  cmd.crc = TelemetryCore::computeCRC(cmd);
  const uint8_t expect_cmd_crc =
      static_cast<uint8_t>(cmd.id) ^ cmd.length ^ 0x11 ^ 0x22 ^ 0x33;
  assert(cmd.crc == expect_cmd_crc);

  // Processing the command should be safe and may emit a response via tx()
  tlm.processCommand(cmd);

  // --- Smoke test for sendStatus() path (SafetyState defined in safety.hpp) ---
  tlm.sendStatus(static_cast<infinity_esc_core::SafetyState>(0), // state enum value
                 12.0f,  // voltage
                 0.5f,   // current
                 30.0f); // temperature

  return 0;
}
