#pragma once
/**
 * @file drivers.hpp
 * @brief Simple driver facades used by Infinity-ESC Core (UART, PWM).
 *
 * NOTE:
 * - Matches the project's existing usage:
 *     drv::PwmDriver pwm_a(0); pwm_a.write(duty);
 *     drv::UartDriver uart; uart.tx(byte); uart.rx(byte);
 * - No abstract interfaces; these are small concrete facades that forward to HAL.
 */

#include <cstdint>
#include "infinity_esc_core/hal_stm32.hpp" // for hal::write_pwm forward

namespace infinity_esc_core::drv {

  /** Minimal UART facade. Implementation is in src/hw/drivers.cpp. */
  class UartDriver {
  public:
    // Transmit one byte; returns void for simplicity in existing code.
    void tx(uint8_t data) const;

    // Try to receive one byte; returns false if no data available.
    bool rx(uint8_t& out) const;
  };

  /** Minimal PWM facade for a single channel. */
  class PwmDriver {
  public:
    explicit PwmDriver(uint8_t channel) : _ch(channel) {}

    // Set duty [0.0f .. 1.0f]; clamping is done in HAL or lower.
    void write(float duty) const {
      hal::write_pwm(_ch, duty);
    }

    [[nodiscard]] uint8_t channel() const { return _ch; }

  private:
    uint8_t _ch;
  };

} // namespace infinity_esc_core::drv
