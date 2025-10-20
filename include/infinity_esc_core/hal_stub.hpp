#pragma once

namespace infinity::esc::hw {

  class HalStub {
  public:
    HalStub() = default;
    static void initialize();
  };

} // namespace infinity::esc::hw
