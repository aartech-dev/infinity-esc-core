#include "infinity_esc_core/current_sense.hpp"
#include <algorithm>
#include <cmath>

namespace infinity_esc_core {

static std::atomic<CurrentSenseConfig> g_cfg{};
static std::atomic<int32_t> g_off_ia{0};
static std::atomic<int32_t> g_off_ib{0};

CurrentSenseConfig board_current_sense_defaults()
{
  // Reasonable defaults for many ESC layouts; override in board layer if needed.
  CurrentSenseConfig c{};
  c.vref         = 3.3f;
  c.adc_bits     = 12;
  c.r_shunt_ohm  = 0.0010f;  // 1 mΩ
  c.gain         = 20.0f;    // e.g., INA gain ~20
  c.mid_counts   = 2048;     // 12-bit mid
  c.abs_i_max_A  = 200.0f;
  c.calib_samples= 512;
  c.calib_delay_us = 50;
  return c;
}

static inline float counts_to_current_A(int32_t counts, const CurrentSenseConfig& c)
{
  const int32_t max_counts = (1 << c.adc_bits) - 1;
  const float k_counts_to_volt = c.vref / static_cast<float>(max_counts);
  // Vsense delta from mid (V)
  const float v_delta = static_cast<float>(counts) * k_counts_to_volt;
  // I = v_delta / (gain * Rshunt)
  const float i = v_delta / (c.gain * c.r_shunt_ohm);
  return i;
}

void current_sense_init(const CurrentSenseConfig& cfg, bool run_auto_calib)
{
  g_cfg.store(cfg, std::memory_order_release);
  // Initial offsets assume mid_counts
  g_off_ia.store(static_cast<int32_t>(cfg.mid_counts), std::memory_order_release);
  g_off_ib.store(static_cast<int32_t>(cfg.mid_counts), std::memory_order_release);

  if (run_auto_calib) {
    current_sense_calibrate(cfg.calib_samples, cfg.calib_delay_us);
  }
}

void current_sense_calibrate(uint16_t samples, uint32_t delay_us)
{
  const auto cfg = g_cfg.load(std::memory_order_acquire);
  // Average multiple raw samples while motor is off
  int64_t acc_ia = 0;
  int64_t acc_ib = 0;
  for (uint16_t i = 0; i < samples; ++i) {
    infinity::esc::hal::AdcSample s{};
    infinity::esc::hal::adc_read_latest(s);
    acc_ia += static_cast<int32_t>(s.raw_i_a);
    acc_ib += static_cast<int32_t>(s.raw_i_b);
    infinity::esc::hal::delay_us(delay_us);
  }
  const auto avg_ia = static_cast<int32_t>(acc_ia / samples);
  const auto avg_ib = static_cast<int32_t>(acc_ib / samples);

  // If the sense path is mid-biased, keep close to mid_counts to avoid drift.
  // Otherwise, accept the measured offset.
  const int32_t off_ia = cfg.mid_counts ? avg_ia : 0;
  const int32_t off_ib = cfg.mid_counts ? avg_ib : 0;

  g_off_ia.store(off_ia, std::memory_order_release);
  g_off_ib.store(off_ib, std::memory_order_release);
}

CurrentSample current_sense_from_adc(const infinity::esc::hal::AdcSample& s)
{
  const auto cfg = g_cfg.load(std::memory_order_acquire);

  const int32_t off_ia = g_off_ia.load(std::memory_order_acquire);
  const int32_t off_ib = g_off_ib.load(std::memory_order_acquire);

  // Signed delta counts from offset
  const int32_t da = static_cast<int32_t>(s.raw_i_a) - off_ia;
  const int32_t db = static_cast<int32_t>(s.raw_i_b) - off_ib;

  float ia = counts_to_current_A(da, cfg);
  float ib = counts_to_current_A(db, cfg);
  float ic = -(ia + ib);

  // Clamp absurd values for safety observability
  const float A = cfg.abs_i_max_A;
  ia = std::clamp(ia, -A, A);
  ib = std::clamp(ib, -A, A);
  ic = std::clamp(ic, -A, A);

  return CurrentSample{ia, ib, ic};
}

CurrentSenseConfig current_sense_config()
{
  return g_cfg.load(std::memory_order_acquire);
}

} // namespace infinity_esc_core
