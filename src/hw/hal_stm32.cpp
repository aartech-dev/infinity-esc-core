#include "infinity_esc_core/hal_stm32.hpp"
#include <chrono>
#include <thread>
#include <algorithm>

namespace infinity::esc::hal {

  // --- Platform-independent stubs ---
  // These are placeholders until real MCU-specific HAL bindings are implemented.

  void init() {
    // TODO: Configure ADC, PWM, timers, UART
  }

  float read_adc(uint8_t channel) {
    // Stub value: simulate analog input as zero
    (void)channel;
    return 0.0f;
  }

  void write_pwm(uint8_t channel, float duty) {
    // Stub: would normally write to a timer compare register
    (void)channel;
    // Clamp to [0, 1] to avoid surprising values downstream
    (void)std::clamp(duty, 0.0f, 1.0f);
  }

  uint32_t get_time_us() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    const auto now = steady_clock::now();
    return static_cast<uint32_t>(
        duration_cast<microseconds>(now - start).count()
    );
  }

  void delay_us(uint32_t usec) {
    std::this_thread::sleep_for(std::chrono::microseconds(usec));
  }

}  // namespace infinity::esc::hal
