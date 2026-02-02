#include "../../include/inf_esc_core/hw/hal_stm32.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

namespace inf_esc_core::hal {

  // --------------------------- Time ---------------------------

  uint32_t get_time_us() {
    using namespace std::chrono;
    static const auto t0 = steady_clock::now();
    return static_cast<uint32_t>(duration_cast<microseconds>(steady_clock::now() - t0).count());
  }

  void delay_us(uint32_t usec) {
    std::this_thread::sleep_for(std::chrono::microseconds(usec));
  }

  // --------------------------- PWM ----------------------------

  void pwm_init(uint32_t /*pwm_freq_hz*/, uint16_t /*deadtime_ns*/) {}
  void pwm_config_bkin(bool /*enable*/, bool /*active_high*/) {}
  void gate_init() {}
  void pwm_arm_outputs(bool /*enable*/) {}
  bool pwm_fault_active() { return false; }
  bool pwm_fault_latched() { return false; }
  void pwm_fault_clear() {}

  static inline float clamp01(float x) { return std::clamp(x, 0.0f, 1.0f); }

  void write_pwm(float a, float b, float c) {
    (void)clamp01(a); (void)clamp01(b); (void)clamp01(c);
  }

  void write_pwm(uint8_t channel, float duty) {
    const float d = clamp01(duty);
    switch (channel) {
    case 0: write_pwm(d, 0.0f, 0.0f); break;
    case 1: write_pwm(0.0f, d, 0.0f); break;
    case 2: write_pwm(0.0f, 0.0f, d); break;
    default: break;
    }
  }

  bool gate_fault_active() { return false; }

  // ---------------------------- ADC ---------------------------

  void adc_init_sync() {}
  void adc_calibrate_offsets(uint16_t /*samples*/, uint32_t /*delay_us*/) {}
  void adc_start() {}

  void adc_read_latest(AdcSample& out) {
    AdcSample s{};
    s.raw_i_a = 2048; s.raw_i_b = 2048;
    s.raw_vbus = 2000; s.raw_temp = 1500;
    s.v_bus = 12.0f; s.temp_c = 35.0f;
    out = s;
  }

  float read_adc(uint8_t /*channel*/) { return 0.0f; }

  // -------------------------- Platform ------------------------

  void init() {
    // Host/CI visibility for board_init_test
    g_init_called = true;
  }

} // namespace inf_esc::hal
