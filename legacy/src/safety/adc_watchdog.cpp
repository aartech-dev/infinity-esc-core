#include "../../include/inf_esc_core/safety/adc_watchdog.hpp"
#include "../../include/inf_esc_core/hal/hal_stm32.hpp"
#include <atomic>
#include <algorithm>

namespace inf_esc_core {

  static AdcWdConfig g_cfg{};
  static std::atomic<AdcWdState> g_state{};
  static uint16_t c_ia = 0, c_ib = 0, c_vb = 0;
  static bool g_inited = false;

  void adcwd_init(const AdcWdConfig& cfg) {
    g_cfg = cfg;
    g_state.store(AdcWdState{}, std::memory_order_release);
    c_ia = c_ib = c_vb = 0;
    g_inited = true;
  }

  static inline bool out_of_range(uint16_t v, uint16_t lo, uint16_t hi) {
    return (v < lo) || (v > hi);
  }

  AdcWdState adcwd_update() {
    if (!g_inited) adcwd_init(AdcWdConfig{});

    hal::AdcSample s{};
    inf_esc_core::hal::adc_read_latest(s);

    AdcWdFault inst = AdcWdFault::None;

    // IA
    if (out_of_range(s.raw_i_a, g_cfg.ia_min, g_cfg.ia_max)) {
      if (++c_ia >= g_cfg.debounce) inst = inst | AdcWdFault::IA;
    } else {
      c_ia = 0;
    }
    // IB
    if (out_of_range(s.raw_i_b, g_cfg.ib_min, g_cfg.ib_max)) {
      if (++c_ib >= g_cfg.debounce) inst = inst | AdcWdFault::IB;
    } else {
      c_ib = 0;
    }
    // VBUS
    if (out_of_range(s.raw_vbus, g_cfg.vbus_min, g_cfg.vbus_max)) {
      if (++c_vb >= g_cfg.debounce) inst = inst | AdcWdFault::VBUS;
    } else {
      c_vb = 0;
    }

    AdcWdState st = g_state.load(std::memory_order_acquire);
    st.instant = inst;
    if (any(inst)) st.latched = st.latched | inst;
    g_state.store(st, std::memory_order_release);
    return st;
  }

  void adcwd_clear() {
    AdcWdState st = g_state.load(std::memory_order_acquire);
    st.latched = AdcWdFault::None;
    g_state.store(st, std::memory_order_release);
  }

  AdcWdState adcwd_last() {
    return g_state.load(std::memory_order_acquire);
  }

} // namespace inf_esc_core
