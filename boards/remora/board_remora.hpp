#pragma once
/**
 * @file board_remora.hpp
 * @brief Remora ESC board mapping and build-time constants.
 *
 * This header is header-only (no global state). Put pin/timer/ADC mapping,
 * preferred defaults (PWM freq, deadtime), and simple board info.
 *
 * NOTE: Values here are placeholders; adjust to the actual Remora schematic.
 * The intent is to keep the core independent while exposing per-board facts.
 */

#include <cstdint>

namespace infinity::esc::board {

  struct BoardInfo {
    const char* name   = "Remora ESC";
    const char* family = "at32f4x1";  // AT32F421 family (adjust if different)
    // Preferred defaults (may be overridden by config_store)
    uint32_t pwm_freq_hz = 20000;
    uint16_t deadtime_ns = 300;
  };

  // Static board info
  inline constexpr BoardInfo info{};

  // --- PWM timers/channels mapping (placeholders, adjust to HW) ---
  struct PwmMap {
    // High-side / Low-side complementary channels for phases U, V, W
    // Example mapping: TIM1 CH1/1N = U, CH2/2N = V, CH3/3N = W
    int tim_pwm = 1;
    int ch_u = 1, ch_v = 2, ch_w = 3;
    bool complementary = true; // high/low with deadtime
  };

  inline constexpr PwmMap pwm_map{};

  // --- ADC channels mapping (raw indices, adjust to HW) ---
  struct AdcMap {
    uint8_t ia = 0;    // phase A current ADC channel
    uint8_t ib = 1;    // phase B current ADC channel
    uint8_t vbus = 2;  // DC bus voltage ADC channel
    uint8_t temp = 3;  // temperature sensor ADC channel
  };

  inline constexpr AdcMap adc_map{};

  // --- UART mapping for eCom/command bus (adjust to HW) ---
  struct UartMap {
    int uart_index = 2; // e.g., USART2
    uint32_t baud = 115200;
  };

  inline constexpr UartMap uart_map{};

  // --- Brake input / comparator / fault pins (BKIN/COMP) ---
  struct FaultPins {
    bool bkin_available = true;
  };

  inline constexpr FaultPins fault_pins{};

  // Optional board-wide init (pins, clocks). Kept minimal here; HAL does heavy lifting.
  inline void init_board() {}

} // namespace infinity::esc::board
