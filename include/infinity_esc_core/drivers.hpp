#pragma once
/**
 * @file drivers.hpp
 * @brief Low-level driver abstractions for ADC, PWM, and UART.
 *
 * Each driver wraps the hardware layer (hal_stm32) with a clean C++ interface.
 * These classes are lightweight handles, not owning any resources.
 */

#include <cstdint>
#include "infinity_esc_core/hal_stm32.hpp"

namespace infinity::esc::drv {

/** ADC input channel driver */
class AdcDriver {
public:
    explicit AdcDriver(uint8_t channel) : _ch(channel) {}

    /** Read normalized value (0.0 – 1.0) from ADC channel */
    [[nodiscard]] float read() const { return hal::read_adc(_ch); }

private:
    uint8_t _ch;
};

/** PWM output driver */
class PwmDriver {
public:
    explicit PwmDriver(uint8_t channel) : _ch(channel) {}

    /** Set PWM duty cycle (0.0 – 1.0) */
    void write(float duty) const { hal::write_pwm(_ch, duty); }

private:
    uint8_t _ch;
};

/** UART telemetry interface */
class UartDriver {
public:
    /** Transmit one byte */
    void tx(uint8_t data) const;

    /** (Stub) Receive one byte if available, returns false if none */
    bool rx(uint8_t& out) const;
};

}  // namespace infinity::esc::drv
