/**
 * @file safety_detectors.cpp
 * @brief Safety detectors implementation (Core).
 *
 * Implements debounce + hysteresis in integer/raw domain and publishes
 * SafetyEvents. No atomics: these run in the inner loop (single producer)
 * and update the Safety latch via Safety publish/commit primitives.
 *
 * Hot path discipline: detector_vbus_update and detector_hardware_trips
 * run on every inner-loop tick. The platform-faults rev_1 symbol is
 * pinned once via detector_reset() at init time so we do not pay a symbol
 * reference per tick.
 *
 * [placeholder-version: safety_detectors.cpp v4]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_platform_faults.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>

namespace {

  using inf_esc_core::base::u16;
  using inf_esc_core::base::u32;
  namespace safety_api = inf_esc_core::loop::common::safety::api;

  // Debounce counters (deterministic).
  static u16 g_cnt_ov = 0;
  static u16 g_cnt_uv = 0;
  static u16 g_cnt_adc_sanity = 0;

  // Edge-trigger latches per fault: publish exactly once on the
  // ok -> tripped transition. Latch clears when the matching debounce
  // counter returns to zero (or, for hardware trips, when the HAL stops
  // reporting the fault). This avoids flooding the safety event ring
  // with one record per tick while a latched fault remains active.
  static bool g_lat_ov = false;
  static bool g_lat_uv = false;
  static bool g_lat_adc_sanity = false;
  static bool g_lat_bkin = false;
  static bool g_lat_gate = false;
  static bool g_lat_host_link = false;
  // Request half of the host-link interlock: set by an update/tune request via
  // inf_esc_core_safety_set_host_link_active. Latches the motor into cutoff
  // until re-armed (active=0). The board host-link probe is the other half.
  static bool g_host_link_requested = false;

  // Compile-time thresholds (raw domain). Override via build defines if needed.
#ifndef INF_ESC_SAFETY_VBUS_OVER_HI_RAW
#define INF_ESC_SAFETY_VBUS_OVER_HI_RAW 3800
#endif

#ifndef INF_ESC_SAFETY_VBUS_OVER_LO_RAW
#define INF_ESC_SAFETY_VBUS_OVER_LO_RAW 3600
#endif

#ifndef INF_ESC_SAFETY_VBUS_UNDER_LO_RAW
#define INF_ESC_SAFETY_VBUS_UNDER_LO_RAW 900
#endif

#ifndef INF_ESC_SAFETY_VBUS_UNDER_HI_RAW
#define INF_ESC_SAFETY_VBUS_UNDER_HI_RAW 1000
#endif

#ifndef INF_ESC_SAFETY_ADC_MIN_RAW
#define INF_ESC_SAFETY_ADC_MIN_RAW 1
#endif

#ifndef INF_ESC_SAFETY_ADC_MAX_RAW
#define INF_ESC_SAFETY_ADC_MAX_RAW 4094
#endif

#ifndef INF_ESC_SAFETY_DEBOUNCE_LIMIT
#define INF_ESC_SAFETY_DEBOUNCE_LIMIT 8
#endif

  static constexpr u16 VBUS_OVER_HI_RAW  = static_cast<u16>(INF_ESC_SAFETY_VBUS_OVER_HI_RAW);
  static constexpr u16 VBUS_OVER_LO_RAW  = static_cast<u16>(INF_ESC_SAFETY_VBUS_OVER_LO_RAW);
  static constexpr u16 VBUS_UNDER_LO_RAW = static_cast<u16>(INF_ESC_SAFETY_VBUS_UNDER_LO_RAW);
  static constexpr u16 VBUS_UNDER_HI_RAW = static_cast<u16>(INF_ESC_SAFETY_VBUS_UNDER_HI_RAW);

  static constexpr u16 ADC_MIN_RAW = static_cast<u16>(INF_ESC_SAFETY_ADC_MIN_RAW);
  static constexpr u16 ADC_MAX_RAW = static_cast<u16>(INF_ESC_SAFETY_ADC_MAX_RAW);

  static constexpr u16 DEBOUNCE_LIMIT = static_cast<u16>(INF_ESC_SAFETY_DEBOUNCE_LIMIT);

  static inline void publish_evt(
      u16 code,
      safety_api::Severity sev,
      safety_api::EventSource src,
      u32 ts,
      u32 ctx) noexcept {

    safety_api::SafetyEvent e{};
    e.code = code;
    e.severity = sev;
    e.source = src;
    e.timestamp = ts;
    e.context = ctx;

    safety_api::publish(e);
  }

} // namespace

namespace inf_esc_core::loop::common::safety {

void detector_reset() noexcept {
  // Linker-pinned revision gate for the platform faults ABI: invoking the
  // noexcept no-op symbol forces it to be required at link time. Done once
  // at init/reset so the inner-loop hot path stays free of the symbol
  // reference.
  inf_esc_core_hal_faults_api_rev_1();

  g_cnt_ov = 0;
  g_cnt_uv = 0;
  g_cnt_adc_sanity = 0;

  g_lat_ov = false;
  g_lat_uv = false;
  g_lat_adc_sanity = false;
  g_lat_bkin = false;
  g_lat_gate = false;
  g_lat_host_link = false;
}

void detector_vbus_update(u16 vbus_raw, u16 adc_flags, u32 timestamp) noexcept {
  // Boards without an ADC vbus channel (e.g. Remora, where vbus reaches
  // the comparator via a divider on PA1 rather than the ADC) publish a
  // sentinel zero with kAdcFlagVbusUnavailable set. Treating that as a
  // real sample would flag adc_sanity (0 < ADC_MIN_RAW) AND under-voltage
  // every tick, latching the safety subsystem and inhibiting motor
  // commutation forever. Skip the entire window when the bit is set.
  if ((adc_flags
       & inf_esc_core::loop::common::adc::input::api::kAdcFlagVbusUnavailable) != 0u) {
    g_cnt_adc_sanity = 0;
    g_cnt_ov = 0;
    g_cnt_uv = 0;
    g_lat_adc_sanity = false;
    g_lat_ov = false;
    g_lat_uv = false;
    return;
  }

  // ADC sanity (raw range guard).
  const bool adc_bad = (vbus_raw < ADC_MIN_RAW) || (vbus_raw > ADC_MAX_RAW);
  if (adc_bad) {
    if (g_cnt_adc_sanity < 0xFFFFu) {
      ++g_cnt_adc_sanity;
    }
  } else {
    g_cnt_adc_sanity = 0;
  }

  if (g_cnt_adc_sanity >= DEBOUNCE_LIMIT) {
    if (!g_lat_adc_sanity) {
      publish_evt(
          0x0003u,
          safety_api::Severity::fatal,
          safety_api::EventSource::adc,
          timestamp,
          static_cast<u32>(vbus_raw));
      g_lat_adc_sanity = true;
    }
  } else if (g_cnt_adc_sanity == 0u) {
    g_lat_adc_sanity = false;
  }

  // Over-voltage window with hysteresis and debounce.
  if (vbus_raw >= VBUS_OVER_HI_RAW) {
    if (g_cnt_ov < 0xFFFFu) {
      ++g_cnt_ov;
    }
  } else if (vbus_raw <= VBUS_OVER_LO_RAW) {
    g_cnt_ov = 0;
  }

  if (g_cnt_ov >= DEBOUNCE_LIMIT) {
    if (!g_lat_ov) {
      publish_evt(
          0x0001u,
          safety_api::Severity::fatal,
          safety_api::EventSource::adc,
          timestamp,
          static_cast<u32>(vbus_raw));
      g_lat_ov = true;
    }
  } else if (g_cnt_ov == 0u) {
    g_lat_ov = false;
  }

  // Under-voltage window with hysteresis and debounce.
  if (vbus_raw <= VBUS_UNDER_LO_RAW) {
    if (g_cnt_uv < 0xFFFFu) {
      ++g_cnt_uv;
    }
  } else if (vbus_raw >= VBUS_UNDER_HI_RAW) {
    g_cnt_uv = 0;
  }

  if (g_cnt_uv >= DEBOUNCE_LIMIT) {
    if (!g_lat_uv) {
      publish_evt(
          0x0002u,
          safety_api::Severity::fatal,
          safety_api::EventSource::adc,
          timestamp,
          static_cast<u32>(vbus_raw));
      g_lat_uv = true;
    }
  } else if (g_cnt_uv == 0u) {
    g_lat_uv = false;
  }
}

void detector_hardware_trips(u32 timestamp) noexcept {
  // Hardware trips: edge-triggered. The HAL keeps reporting a latched
  // fault as long as the underlying register stays asserted, so we
  // emit the safety event only on the ok -> tripped transition and
  // clear the latch when the HAL stops reporting it.
  const bool bkin = (inf_esc_core_hal_fault_bkin_latched() != 0u);
  if (bkin) {
    if (!g_lat_bkin) {
      publish_evt(
          0x0004u,
          safety_api::Severity::fatal,
          safety_api::EventSource::motor,
          timestamp,
          0u);
      g_lat_bkin = true;
    }
  } else {
    g_lat_bkin = false;
  }

  const bool gate = (inf_esc_core_hal_fault_gate_active() != 0u);
  if (gate) {
    if (!g_lat_gate) {
      publish_evt(
          0x0005u,
          safety_api::Severity::fatal,
          safety_api::EventSource::motor,
          timestamp,
          0u);
      g_lat_gate = true;
    }
  } else {
    g_lat_gate = false;
  }
}

void detector_host_link(u32 timestamp) noexcept {
  // Host-link interlock (edge-triggered, mirrors detector_hardware_trips):
  // force a safe stop while the host-link / update-tune channel is present —
  // either the board probe senses the link, or an update/tune request set the
  // active flag. A fatal event latches SafetyMode::cutoff, so the motor coasts
  // before and throughout any update/tune session.
  const bool present =
      (inf_esc_core_hal_host_link_present() != 0u) || g_host_link_requested;
  if (present) {
    if (!g_lat_host_link) {
      publish_evt(
          0x0006u,
          safety_api::Severity::fatal,
          safety_api::EventSource::motor,
          timestamp,
          0u);
      g_lat_host_link = true;
    }
  } else {
    g_lat_host_link = false;
  }
}

} // namespace inf_esc_core::loop::common::safety

// Weak default so a board with no host-link presence hardware links unchanged;
// a board that can sense the WiFi-link dongle / serial host overrides it.
extern "C" __attribute__((weak)) inf_esc_core::base::u8
inf_esc_core_hal_host_link_present() noexcept {
  return 0u;
}

// Request gate: an update/tune request sets active=1 before honoring, so the
// host-link detector coasts the motor on the next inner tick. active=0 re-arms.
extern "C" void inf_esc_core_safety_set_host_link_active(
    inf_esc_core::base::u8 active) noexcept {
  g_host_link_requested = (active != 0u);
}
