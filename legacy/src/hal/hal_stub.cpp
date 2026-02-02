#include "../../include/inf_esc_core/hal/hal_stub.hpp"
#include <iostream>

namespace inf_esc::hw {

  void HalStub::initialize() {
    std::cout << "[HalStub] Hardware abstraction initialized (mock)" << std::endl;
  }

} // namespace inf_esc::hw
