#include <iostream>
#include <thread>
#include <chrono>

// Core API
#include <infinity_esc_core/foc_core.hpp>
#include <infinity_esc_core/telemetry_core.hpp>

// Board abstraction (header-only, from boards/)
#include "board_common.hpp"

using namespace std::chrono_literals;

namespace control   = infinity::esc;
namespace telemetry = infinity::esc;
namespace board     = infinity::esc::board;

int main() {
  std::cout << "Infinity-ESC Core — STM32 example\n";

  // Board info & init
  std::cout << "Board: "  << board::info.name
            << "  (family: " << board::info.family << ")\n";
  board::init_board();

  // Initialize control core (static API, placeholder-safe)
  control::FocCore::init();

  // Optional: Telemetry core (UART mock usage is allowed; not required here)
  telemetry::TelemetryCore tlm{};
  tlm.init(nullptr); // nullptr because there is no real UART driver in this stub

  // Simulated main loop
  for (int i = 0; i < 10; ++i) {
    // Read mock board values
    const float vbus   = board::read_voltage();
    const float ibus   = board::read_current();
    const float temp_c = board::read_temperature();

    // One FOC control step (static API)
    control::FocCore::update();

    // Print status (acts as our "telemetry" in the example)
    std::cout << "[tick " << i << "] "
              << "V=" << vbus << "V, "
              << "I=" << ibus << "A, "
              << "T=" << temp_c << "C\n";

    std::this_thread::sleep_for(100ms);
  }

  std::cout << "Example firmware finished.\n";
  return 0;
}
