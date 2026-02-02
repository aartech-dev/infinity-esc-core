/**
 * @file current_sense.cpp
 * @brief Runtime current-sense conversion and calibration utilities.
 *
 * This file intentionally contains no board-specific references.
 * Defaults (if needed) are obtained via default_current_sense() from
 * current_sense_defaults.cpp, which may be overridden by a board hook.
 */

#include "../../include/inf_esc_core/hw/current_sense.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace inf_esc_core {

static std::atomic<CurrentSenseConfig> g_cfg{};
static std::atomic<int32_t> g_off_ia{0};
static std::atomic<int32_t> g_off_ib{0};

static inline float counts_to_current_A(int32_t counts, const CurrentSenseConfig& c) {
  const int32_t max_counts = (1 << c.adc_bits) - 1;
  const float k_counts_to_volt = c.vref / static_cast<float>(max_counts);
  const float v_delta = static_cast<float>(counts) * k_counts_to_volt;
  return v_delta / (c.gain * c.r_shunt_ohm);
}

void current_sense_init(const CurrentSenseConfig& cfg, bool run_auto_calib) {
  g_cfg.store(cfg, std::memory_order_release);
  g_off_ia.store(static_cast<int32_t>(cfg.mid_counts), std::memory_order_release);
  g_off_ib.store(static_cast<int32_t>(cfg.mid_counts), std::memory_order_release);
  if (run_auto_calib) {
    current_sense_calibrate(cfg.calib_samples, cfg.calib_delay_us);
  }
}

void current_sense_calibrate(uint16_t samples, uint32_t delay_us) {
  const auto cfg = g_cfg.load(std::memory_order_acquire);
  int64_t acc_ia = 0, acc_ib = 0;
  for (uint16_t i = 0; i < samples; ++i) {
    hal::AdcSample s{};
    inf_esc_core::hal::adc_read_latest(s);
    acc_ia += static_cast<int32_t>(s.raw_i_a);
    acc_ib += static_cast<int32_t>(s.raw_i_b);
    hal::delay_us(delay_us);
  }
  const auto avg_ia = static_cast<int32_t>(acc_ia / samples);
  const auto avg_ib = static_cast<int32_t>(acc_ib / samples);
  const int32_t off_ia = cfg.mid_counts ? avg_ia : 0;
  const int32_t off_ib = cfg.mid_counts ? avg_ib : 0;
  g_off_ia.store(off_ia, std::memory_order_release);
  g_off_ib.store(off_ib, std::memory_order_release);
}

CurrentSample current_sense_from_adc(const hal::AdcSample& s) {
  const auto cfg = g_cfg.load(std::memory_order_acquire);
  const int32_t off_ia = g_off_ia.load(std::memory_order_acquire);
  const int32_t off_ib = g_off_ib.load(std::memory_order_acquire);
  const int32_t da = static_cast<int32_t>(s.raw_i_a) - off_ia;
  const int32_t db = static_cast<int32_t>(s.raw_i_b) - off_ib;

  float ia = counts_to_current_A(da, cfg);
  float ib = counts_to_current_A(db, cfg);
  float ic = -(ia + ib);

  const float A = cfg.abs_i_max_A;
  ia = std::clamp(ia, -A, A);
  ib = std::clamp(ib, -A, A);
  ic = std::clamp(ic, -A, A);

  return CurrentSample{ia, ib, ic};
}

CurrentSenseConfig current_sense_config() {
  return g_cfg.load(std::memory_order_acquire);
}

} // namespace inf_esc_core
