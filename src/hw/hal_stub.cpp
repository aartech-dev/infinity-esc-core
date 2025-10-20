#include "infinity_esc_core/hal_stub.hpp"
#include <iostream>

namespace infinity::esc::hw {

  void HalStub::initialize() {
    std::cout << "[HalStub] Hardware abstraction initialized (mock)" << std::endl;
  }

} // namespace infinity::esc::hw
