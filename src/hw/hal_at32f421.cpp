/**
 * @file hal_at32f421.cpp
 * @brief HAL backend for AT32F421 (Remora). Compiles without vendor HAL and
 *        switches to real hardware functions if the headers are available.
 *
 * The implementation follows the free-function HAL facade used by the core.
 */

#include "infinity_esc_core/hal_stm32.hpp" // reuse the same facade header
#include <cstdint>
#include <atomic>

namespace infinity::esc::hal {

// ------------------------------------------------------------------
// Vendor HAL glue (optional)
// ------------------------------------------------------------------
#if __has_include("at32f421.h")
  #define INFINITY_HAS_AT32_HAL 1
  extern "C" {
    #include "at32f421.h"
    #include "at32f421_clock.h"
    // Include other needed HAL/LL headers here...
  }
#else
  #define INFINITY_HAS_AT32_HAL 0
  // Provide minimal dummies to compile on host.
  using at32_dummy_t = int;
#endif

// ------------------------------------------------------------------
// Local state
// ------------------------------------------------------------------
struct AdcOffsets {
  uint16_t ia = 0;
  uint16_t ib = 0;
  uint16_t vbus = 0;
  uint16_t temp = 0;
};

static std::atomic<bool> g_inited{false};
static std::atomic<AdcOffsets> g_off{};
static std::atomic<AdcSample>  g_last{};

// ------------------------------------------------------------------
// Helpers (scaling) — placeholders: adjust to actual Remora dividers
// ------------------------------------------------------------------
static inline float adc_counts_to_vbus(uint16_t raw) {
  // Example divider: Rtop=100k, Rbot=4.7k → scale ~ ( (raw/4095) * 3.3 ) * ((100k+4.7k)/4.7k )
  // Replace with real values once confirmed.
  constexpr float VREF = 3.3f;
  constexpr float MAXC = 4095.0f;
  constexpr float SCALE = (104700.0f / 4700.0f);
  return (raw / MAXC) * VREF * SCALE;
}

static inline float adc_counts_to_temp_c(uint16_t raw) {
  // Placeholder: linear mapping around NTC mid. Replace with Steinhart-Hart.
  constexpr float VREF = 3.3f;
  constexpr float MAXC = 4095.0f;
  const float v = (raw / MAXC) * VREF;
  // Simple linear: 0.5V -> 25C, +10mV/°C
  return 25.0f + (v - 0.5f) * 100.0f;
}

// ------------------------------------------------------------------
// HAL facade
// ------------------------------------------------------------------
void init() {
#if INFINITY_HAS_AT32_HAL
  // TODO: Configure system clock, GPIO, ADC, TIM, UART for Remora.
  // Minimal “safe” defaults here; real init should be in board bring-up.
#endif
  g_inited.store(true, std::memory_order_release);
}

void gate_init() {
#if INFINITY_HAS_AT32_HAL
  // TODO: configure gate driver enable pin (GPIO) as output, default off
#endif
}

void pwm_init(uint32_t pwm_freq_hz, uint16_t deadtime_ns) {
  (void)pwm_freq_hz; (void)deadtime_ns;
#if INFINITY_HAS_AT32_HAL
  // TODO: set up TIM1 (or chosen timer) in center-aligned mode with complementary outputs
#endif
}

void pwm_config_bkin(bool enable, bool active_high) {
  (void)enable; (void)active_high;
#if INFINITY_HAS_AT32_HAL
  // TODO: route comparator or external pin to BKIN, configure polarity
#endif
}

void pwm_arm_outputs(bool enable) {
  (void)enable;
#if INFINITY_HAS_AT32_HAL
  // TODO: MOE/OSSx bits and GPIO gate enable
#endif
}

bool pwm_fault_active() {
#if INFINITY_HAS_AT32_HAL
  // TODO: read BKIN/BRK flags
  return false;
#else
  return false;
#endif
}

void adc_init_sync() {
#if INFINITY_HAS_AT32_HAL
  // TODO: ADC configuration: dual phase current, vbus, temp; trigger from TIM
#endif
}

void adc_calibrate_offsets(uint16_t samples, uint32_t inter_sample_delay_us) {
  (void)samples; (void)inter_sample_delay_us;
  AdcOffsets off{};
#if INFINITY_HAS_AT32_HAL
  // TODO: sample raw channels while outputs disabled; compute offsets
  // For now, assume mid-scale for currents and measured vbus/temp offsets = 0
#endif
  off.ia = 2048;
  off.ib = 2048;
  off.vbus = 0;
  off.temp = 0;
  g_off.store(off, std::memory_order_release);
}

void adc_start() {
#if INFINITY_HAS_AT32_HAL
  // TODO: enable ADC + DMA
#endif
}

void adc_read_latest(AdcSample& out) {
  // Produce a stable snapshot; on MCU this should read from DMA buffer
  AdcSample s{};
#if INFINITY_HAS_AT32_HAL
  // TODO: Read latest raw conversions from DMA capture (ia, ib, vbus, temp)
  // Here we stub zeros so the core stays functional on host.
  s.raw_i_a = 2048;
  s.raw_i_b = 2048;
  s.raw_vbus = 2000;
  s.raw_temp = 1500;
#else
  s.raw_i_a = 2048;
  s.raw_i_b = 2048;
  s.raw_vbus = 2000;
  s.raw_temp = 1500;
#endif

  // Convert scaled fields
  s.v_bus = adc_counts_to_vbus(s.raw_vbus);
  s.temp_c = adc_counts_to_temp_c(s.raw_temp);

  g_last.store(s, std::memory_order_release);
  out = s;
}

uint32_t get_time_us() {
  // Fallback monotonic counter based on C++ steady clock; MCU should use a timer.
  using namespace std::chrono;
  static const auto t0 = steady_clock::now();
  return (uint32_t)duration_cast<microseconds>(steady_clock::now() - t0).count();
}

void delay_us(uint32_t usec) {
#if INFINITY_HAS_AT32_HAL
  // TODO: precise udelay using a hardware timer if desired
#endif
  // Host fallback
  std::this_thread::sleep_for(std::chrono::microseconds(usec));
}

float read_adc(uint8_t /*channel*/) {
  // Not used directly in the core; adc_read_latest() is preferred.
  return 0.0f;
}

void write_pwm(uint8_t /*channel*/, float /*duty*/) {
  // SVPWM backend writes to timer compare registers; this free-function is unused here.
}

} // namespace infinity::esc::hal
