#include <infinity_esc_core/foc_core.hpp>
#include <infinity_esc_core/telemetry_core.hpp>
#include <infinity_esc_core/hal_stub.hpp>

#include <chrono>
#include <thread>
#include <iostream>

using namespace infinity::esc;

namespace telemetry = infinity::esc;

int main() {
  std::cout << "Infinity-ESC Core — STM32 example" << std::endl;

  // Hardware abstraction stub
  hw::HalStub hal;
  hw::HalStub::initialize();

  // Motor control core (static API)
  FocCore::init();

  // Telemetry (UART mock)
  TelemetryCore telemetry;
  telemetry.init(nullptr); // nullptr because there are no real UART

  // Main control loop (simulation)
  for (int i = 0; i < 10; ++i) {
    FocCore::update();

    // Fake telemetry send (mock data)
    telemetry.sendStatus(SafetyState::OK, 12.3f, 1.4f, 36.0f);

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::cout << "Example firmware finished." << std::endl;
  return 0;
}
