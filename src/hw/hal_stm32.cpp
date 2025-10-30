#include "infinity_esc_core/hal_stm32.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

namespace infinity::esc::hal {

// Internal storage (host)
bool g_init_called = false;              // <-- definition for the test hook
static std::atomic<bool> g_inited{false};
// NOTE: keep AdcSample non-atomic on host to avoid 16-byte atomic lib dependency
static AdcSample g_last{};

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

void pwm_init(uint32_t /*pwm_freq_hz*/, uint16_t /*deadtime_ns*/) {
  // Stub: real backends configure timers/timing here.
}

void pwm_config_bkin(bool /*enable*/, bool /*active_high*/) {
  // Stub: configure BKIN/comparator etc.
}

void gate_init() {
  // Stub: some boards have an explicit gate enable pin. No-op on host.
}

void pwm_arm_outputs(bool /*enable*/) {
  // Stub: MOE + gate driver pin
}

bool pwm_fault_active() {
  // Stub: no instantaneous hardware fault on host
  return false;
}

bool pwm_fault_latched() {
  // Host: no latching implemented; always false
  return false;
}

void pwm_fault_clear() {
  // Host: nothing to clear
}

static inline float clamp01(float x) {
  return std::clamp(x, 0.0f, 1.0f);
}

void write_pwm(float a, float b, float c) {
  // Host stub: just clamp; a real backend writes timer compare registers.
  (void)clamp01(a);
  (void)clamp01(b);
  (void)clamp01(c);
}

void write_pwm(uint8_t channel, float duty) {
  const float d = clamp01(duty);
  switch (channel) {
    case 0: write_pwm(d, 0.0f, 0.0f); break;
    case 1: write_pwm(0.0f, d, 0.0f); break;
    case 2: write_pwm(0.0f, 0.0f, d); break;
    default: /* ignore invalid channel */ break;
  }
}

bool gate_fault_active() {
  // Host stub: treat as no external gate fault
  return false;
}

// ---------------------------- ADC ---------------------------

void adc_init_sync() {
  // Stub: configure ADC and trigger a source
}

void adc_calibrate_offsets(uint16_t /*samples*/, uint32_t /*inter_sample_delay_us*/) {
  // Stub: nothing to do on host
}

void adc_start() {
  // Stub: start conversions
}

void adc_read_latest(AdcSample& out) {
  // Produce deterministic, safe placeholder numbers
  AdcSample s{};
  s.raw_i_a = 2048;
  s.raw_i_b = 2048;
  s.raw_vbus = 2000;
  s.raw_temp = 1500;
  s.v_bus = 12.0f;
  s.temp_c = 35.0f;
  g_last = s;   // plain store (non-atomic to avoid libatomic)
  out = s;
}

float read_adc(uint8_t /*channel*/) {
  // Host helper: not wired, return 0.0 (volts)
  return 0.0f;
}

// -------------------------- Platform ------------------------

void init() {
  g_inited.store(true, std::memory_order_release);
  g_init_called = true;               // <-- signal for the unit test
}

} // namespace infinity::esc::hal
