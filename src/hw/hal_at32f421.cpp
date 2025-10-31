#include "infinity_esc_core/hal_stm32.hpp" // reuse facade
#include <atomic>
#include <cstdint>
#include <thread>
#include <chrono>

namespace infinity_esc_core::hal {

#if __has_include("at32f421.h")
  #define INFINITY_HAS_AT32_HAL 1
  extern "C" {
    #include "at32f421.h"
    #include "at32f421_clock.h"
  }
#else
  #define INFINITY_HAS_AT32_HAL 0
#endif

struct AdcOffsets {
  uint16_t ia = 2048;
  uint16_t ib = 2048;
  uint16_t vbus = 0;
  uint16_t temp = 0;
};

static std::atomic<bool> g_inited{false};
static std::atomic<AdcOffsets> g_off{};
static std::atomic<AdcSample>  g_last{};

static inline float adc_counts_to_vbus(uint16_t raw) {
  constexpr float VREF = 3.3f;
  constexpr float MAXC = 4095.0f;
  constexpr float SCALE = (104700.0f / 4700.0f); // 100k + 4.7k : 4.7k  (placeholder)
  return (raw / MAXC) * VREF * SCALE;
}

static inline float adc_counts_to_temp_c(uint16_t raw) {
  constexpr float VREF = 3.3f;
  constexpr float MAXC = 4095.0f;
  const float v = (raw / MAXC) * VREF;
  return 25.0f + (v - 0.5f) * 100.0f; // placeholder
}

void init() {
#if INFINITY_HAS_AT32_HAL
  // TODO: clocks/peripheral enables
#endif
  g_inited.store(true, std::memory_order_release);
}

void gate_init() {
#if INFINITY_HAS_AT32_HAL
  // TODO: GPIO gate enable pin
#endif
}

void pwm_init(uint32_t /*pwm_freq_hz*/, uint16_t /*deadtime_ns*/) {
#if INFINITY_HAS_AT32_HAL
  // TODO: TIM1 center-aligned complementary outputs
#endif
}

void pwm_config_bkin(bool /*enable*/, bool /*active_high*/) {
#if INFINITY_HAS_AT32_HAL
  // TODO: comparator/external BKIN
#endif
}

void pwm_arm_outputs(bool /*enable*/) {
#if INFINITY_HAS_AT32_HAL
  // TODO: MOE, OSSI/OSSR and gate pin
#endif
}

bool pwm_fault_active() {
#if INFINITY_HAS_AT32_HAL
  // TODO: check BRK flags
  return false;
#else
  return false;
#endif
}

void adc_init_sync() {
#if INFINITY_HAS_AT32_HAL
  // TODO: ADC configuration with timer trigger
#endif
}

void adc_calibrate_offsets(uint16_t /*samples*/, uint32_t /*inter_sample_delay_us*/) {
  AdcOffsets off{};
  off.ia = 2048; off.ib = 2048; off.vbus = 0; off.temp = 0;
  g_off.store(off, std::memory_order_release);
}

void adc_start() {
#if INFINITY_HAS_AT32_HAL
  // TODO: enable ADC + DMA
#endif
}

void adc_read_latest(AdcSample& out) {
  AdcSample s{};
#if INFINITY_HAS_AT32_HAL
  // TODO: read DMA snapshot
  s.raw_i_a = 2048; s.raw_i_b = 2048; s.raw_vbus = 2000; s.raw_temp = 1500;
#else
  s.raw_i_a = 2048; s.raw_i_b = 2048; s.raw_vbus = 2000; s.raw_temp = 1500;
#endif
  s.v_bus = adc_counts_to_vbus(s.raw_vbus);
  s.temp_c = adc_counts_to_temp_c(s.raw_temp);
  g_last.store(s, std::memory_order_release);
  out = s;
}

uint32_t get_time_us() {
  using namespace std::chrono;
  static const auto t0 = steady_clock::now();
  return (uint32_t)duration_cast<microseconds>(steady_clock::now() - t0).count();
}

void delay_us(uint32_t usec) {
#if INFINITY_HAS_AT32_HAL
  // TODO: hardware timer delay
#endif
  std::this_thread::sleep_for(std::chrono::microseconds(usec));
}

float read_adc(uint8_t /*channel*/) { return 0.0f; }
void  write_pwm(uint8_t /*channel*/, float /*duty*/) {}

} // namespace infinity::esc::hal
