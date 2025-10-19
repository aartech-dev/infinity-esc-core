#pragma once
/**
 * @file board_common.hpp
 * @brief Common definitions for all supported Infinity-ESC boards.
 */

#include <cstdint>

namespace infinity::esc::board {

  struct Common {
    static constexpr float ADC_REF_VOLTAGE = 3.3f;
    static constexpr uint16_t ADC_RESOLUTION = 4096;

    /** Convert ADC value to voltage. */
    static constexpr float adcToVoltage(uint16_t value) {
      return (value * ADC_REF_VOLTAGE) / static_cast<float>(ADC_RESOLUTION);
    }
  };

} // namespace infinity::esc::board
