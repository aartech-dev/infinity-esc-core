#pragma once
/**
 * @file drivers.hpp
 * @brief Minimal hardware driver abstractions (UART, ADC, PWM) for Infinity-ESC Core.
 *
 * NOTE:
 * - This header intentionally avoids vendor/HAL-specific types, so the core is portable.
 * - Boards provide concrete implementations; tests may use stubs/mocks.
 * - Keep this API small and stable.
 */

#include <cstdint>

namespace infinity::esc::drv {

  /** UART driver abstraction. */
  class UartDriver {
  public:
    virtual ~UartDriver() = default;

    // Initialize the UART. Return true on success.
    virtual bool init(uint32_t baudrate) = 0;

    // Transmit a single byte. Return true on success.
    virtual bool tx(uint8_t byte) = 0;

    // Receive a single byte if available. Return true on success and write to 'out'.
    virtual bool rx(uint8_t& out) = 0;
  };

  /** ADC driver abstraction (indexed channels). */
  class AdcDriver {
  public:
    virtual ~AdcDriver() = default;

    // Initialize the ADC peripheral(s). Return true on success.
    virtual bool init() = 0;

    // Read raw ADC value from channel (0..N). Return true on success.
    virtual bool readRaw(uint8_t channel, uint16_t& out) = 0;

    // Read converted voltage for channel (volts). Return true on success.
    virtual bool readVoltage(uint8_t channel, float& volts) = 0;
  };

  /** PWM driver abstraction (three-phase duty 0.0..1.0). */
  class PwmDriver {
  public:
    virtual ~PwmDriver() = default;

    // Initialize timer(s) for 3-phase PWM. Return true on success.
    virtual bool init(float pwm_frequency_hz) = 0;

    // Set phase U,V,W duty. Values are clamped to [0,1].
    virtual void setDuty(float duty_u, float duty_v, float duty_w) = 0;

    // Enable or disable PWM outputs (gate enable).
    virtual void setEnabled(bool enabled) = 0;
  };

} // namespace infinity::esc::drv
