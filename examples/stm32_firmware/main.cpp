#include <infinity_esc_core/control/foc_core.hpp>
#include <infinity_esc_core/telemetry/telemetry_core.hpp>
#include <infinity_esc_core/hw/hal_stub.hpp>
#include <chrono>
#include <thread>
#include <iostream>

using namespace infinity::esc;

int main() {
  std::cout << "Infinity-ESC Core — STM32 example" << std::endl;

  // Hardware abstraction stub
  hw::HalStub hal;
  hal.initialize();

  // Motor control core
  control::FocCore foc(hal);
  foc.configureDefaults();

  // Telemetry stub
  telemetry::TelemetryCore telemetry;
  telemetry.initialize();

  // Main control loop (simulation)
  for (int i = 0; i < 10; ++i) {
    foc.update();
    telemetry.send(foc.status());
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::cout << "Example firmware finished." << std::endl;
  return 0;
}
