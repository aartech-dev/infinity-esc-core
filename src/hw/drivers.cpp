#include "infinity_esc_core/drivers.hpp"
#include <cstdio>

namespace infinity_esc_core::drv {

  void UartDriver::tx(uint8_t data) const {
    // Stub: print to stdout for simulation
    std::putchar(static_cast<int>(data));
  }

  bool UartDriver::rx(uint8_t& out) const {
    // Stub: no real UART input in simulation
    (void)out;
    return false;
  }

} // namespace infinity::esc::drv
