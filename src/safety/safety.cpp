#include "infinity_esc_core/safety.hpp"
#include "infinity_esc_core/hal_stm32.hpp"

#include <cmath>
#include <atomic>
#include <algorithm>

namespace infinity_esc_core {

static SafetyLimits  g_lims{};
static std::atomic<SafetyStatus> g_status{};
static uint16_t g_cnt_ov = 0, g_cnt_uv = 0, g_cnt_ot = 0;
static uint16_t g_cnt_adc = 0;
static bool g_inited = false;

static inline bool finitef_(float x) { return std::isfinite(x); }

void safety_init(const SafetyLimits& lims) {
  g_lims = lims;
  g_status.store(SafetyStatus{}, std::memory_order_release);
  g_cnt_ov = g_cnt_uv = g_cnt_ot = g_cnt_adc = 0;
  g_inited = true;
}

static Fault eval_instantaneous_() {
  using namespace infinity::esc::hal;

  Fault inst = Fault::None;

  // Read latest analogs
  infinity::esc::hal::AdcSample s{};
  adc_read_latest(s);

  // ADC sanity
  const bool adc_bad =
    (!finitef_(s.v_bus)) || (!finitef_(s.temp_c)) ||
    (s.raw_vbus < g_lims.adc_min_raw) || (s.raw_vbus > g_lims.adc_max_raw);
  if (adc_bad) ++g_cnt_adc; else g_cnt_adc = 0;
  if (g_cnt_adc >= g_lims.n_debounce) inst |= Fault::AdcInvalid;

  // Voltage windows + debounce + hysteresis
  if (s.v_bus >= g_lims.vbus_over_hi) { ++g_cnt_ov; } else if (s.v_bus <= g_lims.vbus_over_lo) { g_cnt_ov = 0; }
  if (g_cnt_ov >= g_lims.n_debounce) inst |= Fault::OverVoltage;

  if (s.v_bus <= g_lims.vbus_under_lo) { ++g_cnt_uv; } else if (s.v_bus >= g_lims.vbus_under_hi) { g_cnt_uv = 0; }
  if (g_cnt_uv >= g_lims.n_debounce) inst |= Fault::UnderVoltage;

  // Temperature + debounce + hysteresis
  if (s.temp_c >= g_lims.temp_over_hi) { ++g_cnt_ot; } else if (s.temp_c <= g_lims.temp_over_lo) { g_cnt_ot = 0; }
  if (g_cnt_ot >= g_lims.n_debounce) inst |= Fault::OverTemp;

  // BKIN latch
  if (infinity::esc::hal::pwm_fault_latched()) {
    inst |= Fault::BkinTrip;
  }

  // Gate driver's nFAULT pin (active-low by default via HAL polarity)
  if (infinity::esc::hal::gate_fault_active()) {
    inst |= Fault::GateFaultPin;
  }

  return inst;
}

SafetyStatus safety_update(float /*dt_s*/) {
  SafetyStatus st = g_status.load(std::memory_order_acquire);
  if (!g_inited) {
    safety_init(SafetyLimits{});
    st = g_status.load(std::memory_order_acquire);
  }

  const Fault inst = eval_instantaneous_();

  // Latch any faults observed
  Fault lat = st.latched;
  if (any(inst)) lat |= inst;

  st.instant = inst;
  st.latched = lat;
  st.ok = !any(st.latched);

  // If any fault is latched, disarm outputs immediately (idempotent)
  if (!st.ok) {
    infinity::esc::hal::pwm_arm_outputs(false);
  }

  g_status.store(st, std::memory_order_release);
  return st;
}

void safety_clear_latched() {
  SafetyStatus st = g_status.load(std::memory_order_acquire);
  st.latched = Fault::None;
  st.ok = !any(st.latched);

  // Also clear BKIN inside HAL, but keep outputs disarmed until caller arms.
  infinity::esc::hal::pwm_fault_clear();

  g_status.store(st, std::memory_order_release);
}

SafetyStatus safety_last_status() {
  return g_status.load(std::memory_order_acquire);
}

} // namespace infinity_esc_core
