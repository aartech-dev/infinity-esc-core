#include "../../include/inf_esc_core/hw/drivers.hpp"
#include <cstdio>

namespace inf_esc_core::drv {

  void UartDriver::tx(uint8_t data) const {
    // Stub: print to stdout for simulation
    std::putchar(static_cast<int>(data));
  }

  bool UartDriver::rx(uint8_t& out) const {
    // Stub: no real UART input in simulation
    (void)out;
    return false;
  }

} // namespace inf_esc::drv
