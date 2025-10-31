#pragma once
/**
 * @file drivers.hpp
 * @brief Minimal hardware driver abstractions (UART, ADC, PWM) for Infinity-ESC Core.
 *
 * These interfaces purposely avoid HAL-specific types, so the core stays portable.
 * Real board layers implement these using vendor HALs; tests may use stub/mock versions.
 */

#include <cstdint>
#include <cstddef>

namespace infinity_esc_core::drv {

  /** UART driver abstraction. */
  class UartDriver {
  public:
    virtual ~UartDriver() = default;

    /** Initialize UART with a given baudrate. Return true on success. */
    virtual bool init(uint32_t baudrate) = 0;

    /** Transmit one byte (blocking or FIFO-backed). Return true on success. */
    virtual bool tx(uint8_t byte) = 0;

    /** Receive one byte if available. Return true on success and write to out. */
    virtual bool rx(uint8_t& out) = 0;
  };

  /** ADC driver abstraction (simple indexed-channels model). */
  class AdcDriver {
  public:
    virtual ~AdcDriver() = default;

    /** Initialize ADC; return true on success. */
    virtual bool init() = 0;

    /** Read raw ADC value from channel (0..N). Return true on success. */
    virtual bool readRaw(uint8_t channel, uint16_t& out) = 0;

    /** Optional: read converted voltage. Default impl may derive from readRaw(). */
    virtual bool readVoltage(uint8_t channel, float& volts) = 0;
  };

  /** PWM driver abstraction (three-phase duty control 0.0..1.0). */
  class PwmDriver {
  public:
    virtual ~PwmDriver() = default;

    /** Initialize timer(s) for 3-phase PWM. */
    virtual bool init(float pwm_frequency_hz) = 0;

    /** Set U,V,W duty (0.0..1.0). Values outside are clamped. */
    virtual void setDuty(float duty_u, float duty_v, float duty_w) = 0;

    /** Enable/disable PWM outputs (gate enable). */
    virtual void setEnabled(bool enabled) = 0;
  };

} // namespace infinity::esc::drv

#error "legacy/drivers.hpp is deprecated. Use <infinity_esc_core/drivers.hpp> instead."
